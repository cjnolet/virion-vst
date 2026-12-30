#!/usr/bin/env python3
"""Qualify canonical TI2 Comb records, buffer aliases and transaction joins."""
import argparse
import importlib.metadata
import json
import subprocess
from pathlib import Path

from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace
from extract_effect_presets import extract, require
from extract_filterbank_comb import recover
from extract_biquad_denominator import FIRMWARE_SHA256


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("firmware", "original-source", "original-build", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--ubsan", action="store_true")
    parser.add_argument("--component", choices=("all", "gain", "reader", "comb"), default="all")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    require(not args.output.exists(), "Use a fresh receipt")
    require(sha256(args.firmware) == FIRMWARE_SHA256, "Unexpected firmware")
    _, _, memory, origin = extract(args.firmware.read_bytes())
    payload, recipe = recover(memory)
    report = dict(**origin, scope="Original Comb components and explicit canonical-word endpoint; native joins use synthetic contract fixtures, not complete preset or hardware qualification", ubsan=args.ubsan, runs=[])
    report["dsp_lab"] = json.loads(importlib.metadata.distribution("freqheads-dsp-lab").read_text("direct_url.json"))
    header_names = (
        "ti2_gain_buffer.hpp", "ti2_delay_buffer.hpp", "ti2_delay_writer_buffer.hpp",
        "ti2_tape_delay_word.hpp", "ti2_tape_delay_memory.hpp", "ti2_filterbank_comb_memory.hpp",
        "ti2_word_output_resources.hpp", "ti2_word_output_runtime.hpp",
        "ti2_classic_eq_phaser_word.hpp", "ti2_classic_chorus_word.hpp",
        "ti2_classic_delay.hpp", "ti2_classic_reverb.hpp",
    )
    report["headers_sha256"] = {name: sha256(root / "include/virion" / name) for name in header_names}
    report["driver_sha256"] = sha256(Path(__file__))

    def run(name, command, original=False):
        command = [str(value) for value in command]
        result = subprocess.run(command, capture_output=True, text=True, timeout=240)
        report["runs"].append(dict(name=name, command=command, exit=result.returncode, stdout=result.stdout, stderr=result.stderr))
        print(name, result.returncode, flush=True)
        require(result.returncode == 0, name + " failed")
        require(not result.stderr, name + " emitted diagnostics")
        if original:
            require(result.stdout.count("MMU based DSP memory setup successful") == 1, "Genuine MMU required")

    try:
        with audio_workspace() as scratch:
            seed, resource, plan = scratch / "seed", scratch / "comb.bin", scratch / "plan"
            resource.write_bytes(payload)
            with seed.open("w") as stream:
                for area, name in enumerate(("P", "X", "Y")):
                    for address, word in memory[name].items():
                        stream.write(f"{area:x} {address:x} {word:x}\n")
                for address, word in memory["EXTERNAL"].items():
                    stream.write(f"0 {address:x} {word:x}\n")
            bindings = {}
            buffers = {0x578D6: 0x72000, 0x578D7: 0x72200, 0x578D8: 0x73000, 0x578D9: 0x73200, 0x57929: 0x74000, 0x57932: 0x74200, 0x5790A: 0x74400}

            def resolve(value):
                if value < 0x800000:
                    return value
                identity = value & 0x7FFFF
                if identity in buffers:
                    return buffers[identity]
                if identity not in bindings:
                    bindings[identity] = 0x60000 + len(bindings) * 16
                return bindings[identity]

            plan.write_text("\n".join(f'{node["descriptor"]:x} ' + " ".join(f"{resolve(value):x}" for value in node["args"]) for node in recipe["nodes"]) + "\n")
            cpu = args.original_source / "source/cpu/dsp56300/source"
            libs = args.original_build / "dsp"
            libraries = [libs / "dsp56kEmu/libdsp56kEmu.a", libs / "dsp56kBase/libdsp56kBase.a", libs / "asmjit/libasmjit.a"]
            report["libraries_sha256"] = {str(path.relative_to(args.original_build)): sha256(path) for path in libraries}
            flags = ["-std=c++17", "-Wall", "-Wextra", "-Werror", "-pedantic", "-I" + str(root / "include"), "-I" + str(get_include()), "-isystem", "/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1"]
            extra = ["-O1", "-fsanitize=undefined", "-fno-sanitize-recover=all"] if args.ubsan else ["-O2"]
            for component, stem in (("gain", "gain_buffer"), ("reader", "delay_buffer"), ("comb", "filterbank_comb_memory")):
                if args.component not in ("all", component):
                    continue
                source = root / "comparison/reference" / (stem + "_check.cpp")
                binary = scratch / stem
                report.setdefault("original_sources_sha256", {})[stem] = sha256(source)
                run(stem + "-build", ["c++", *flags, *extra, "-DDSP56300_DEBUGGER=0", "-DASMJIT_STATIC", "-isystem", cpu, "-isystem", cpu / "asmjit/src", source, *libraries, "-lpthread", "-o", binary])
                run(stem + "-original", [binary, seed, *([resource, plan] if component == "comb" else [])], original=True)
            if args.component in ("all", "comb"):
                for stem in ("ti2_filterbank_comb_memory", "ti2_control_filterbank_comb_memory", "ti2_filterbank_comb", "ti2_word_output", "ti2_control_classic_eq_phaser", "ti2_control_classic_chorus", "ti2_classic_delay_word", "ti2_classic_reverb", "ti2_control_raw511_late_delay"):
                    source, binary = root / "tests" / (stem + "_test.cpp"), scratch / stem
                    report.setdefault("native_sources_sha256", {})[stem] = sha256(source)
                    run(stem + "-build", ["c++", *flags, *extra, source, root / "tests/allocation_probe.cpp", "-o", binary])
                    run(stem + "-native", [binary])
    finally:
        report["scratch_removed"] = not scratch.exists()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        write_json(args.output, report)


if __name__ == "__main__":
    main()
