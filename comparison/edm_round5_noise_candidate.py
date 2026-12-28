"""Private TI2 static high-Noise-Color hypothesis; not a shipping implementation."""
import argparse
import json
import subprocess
import sys
from pathlib import Path

from dsp_lab.cpp import get_include
from dsp_lab.provenance import sha256, write_json
from dsp_lab.workspace import audio_workspace, run_case

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'private/edm-parity-round5-root'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--attempt', default='')
    parser.add_argument('--color-model', choices=['baseline','high','full'], default='high')
    parser.add_argument('--strict-static',action='store_true')
    parser.add_argument('--source-units', action='store_true')
    parser.add_argument('--filter-units',action='store_true')
    parser.add_argument('--filter-unit-domain', choices=['advanced','classic'], default='advanced')
    parser.add_argument('--control-source', choices=['noise','classic'], default='noise')
    parser.add_argument('--control-colors', type=int, nargs='+', choices=range(128))
    parser.add_argument('--control-cutoffs', type=int, nargs='+', choices=range(128))
    parser.add_argument('--control-fm-probe', action='store_true')
    parser.add_argument('--control-fm-source', type=int, choices=range(4), default=3)
    parser.add_argument('--control-noise-volume', type=int, choices=range(128), default=127)
    parser.add_argument('--cohort', choices=['controls','bank'], default='controls')
    parser.add_argument('--qualified-controls', type=Path)
    args = parser.parse_args()
    if args.color_model=='full' and not args.strict_static:parser.error('full prototype requires strict static-route admission')
    if args.attempt and not all(c.isalnum() or c == '-' for c in args.attempt):
        parser.error('invalid attempt label')
    suffix = '-'+args.attempt if args.attempt else ''
    records = OUT / ('noise-word-stress-native.json' if args.color_model=='full' else 'noise-component-summary.json')
    reference_words=json.loads(records.read_text())
    if args.color_model=='full':
        pairs={int(c):v for c,v in reference_words['private_effective_color_coefficients_q23'].items()}
        assert set(pairs)==set(range(128))-{64}
        assert reference_words['native_kernel'] and max(r['max_abs_lsb'] for r in reference_words['rows'])==0
        assert sha256(ROOT/'comparison/reference/noise_color_native_probe.hpp')==reference_words['native_adapter_sha256']
    else:
        pairs = {int(c):v for c,v in reference_words['private_high_color_pairs_q23'].items()}
        assert set(pairs) == set(range(65, 128))
    engine = ROOT / 'include/virion/engine.hpp'
    original = engine.read_text()
    report = dict(scope=__doc__, baseline_commit='1a1874caf9558e8bc5010ea0e723f067ea565e2b',
                  script_sha256=sha256(Path(__file__)), original_header_sha256=sha256(engine),
                  coefficient_records_sha256=sha256(records), cases='exact prior18 control recipe')
    report.update(color_model=args.color_model,strict_static=args.strict_static,original_noise_source_units=args.source_units,
                  filter_word_units=args.filter_units,cohort=args.cohort,
                  filter_unit_domain=args.filter_unit_domain,control_source=args.control_source,
                  control_colors=args.control_colors,control_cutoffs=args.control_cutoffs,
                  control_fm_probe=args.control_fm_probe,control_fm_source=args.control_fm_source,
                  control_noise_volume=args.control_noise_volume)
    result = OUT / ('noise-hp-prototype-build'+suffix+'.json')
    assert not result.exists()
    with audio_workspace() as work:
        try:
            overlay = work / 'virion'
            overlay.mkdir()
            table = ('#pragma once\n#include <dsp_lab/runtime_filters.hpp>\n'
                     'namespace virion_noise_probe {\n'
                     'inline constexpr double coefficients[63][2] = {\n' +
                     ''.join(f'{{{pairs[c][0]}/8388608.,{pairs[c][1]}/8388608.}},\n' for c in range(65, 128)) +
                     '};\n}\n')
            changed = original
            if args.color_model=='full':
                table=('#pragma once\n#include "noise_color_native_probe.hpp"\nnamespace virion_noise_probe {\n'
                       'inline constexpr std::int32_t colorWords[128][3] = {\n'+
                       ''.join('{'+','.join(map(str,pairs.get(c,[0,0,0])))+'},\n' for c in range(128))+'};\n}\n')
            if args.color_model!='baseline':
                (overlay / 'ti2_noise_color_probe.hpp').write_text(table)
                changed = changed.replace('#pragma once\n', '#pragma once\n#include "ti2_noise_color_probe.hpp"\n', 1)
            old = 'dtSub = 0.0, noiseLow = 0.;'
            assert changed.count(old) == 1
            if args.color_model=='high':changed = changed.replace(old, 'dtSub = 0.0, noiseLow = 0., noiseColorInput = 0.;')
            if args.color_model=='full':changed=changed.replace(old,old+'\n        ti2::research::NoiseColorHistory noiseColorHistory{};\n        unsigned noiseColorCursor=0;')
            old = '        lane.noiseLow = dsp_lab::runtime::smooth(lane.noiseLow,white,voice.tiNoisePole);'
            assert changed.count(old) == 1
            hypothesis = '''        const auto rawColor = unsigned(patch_.tiModulation.noiseColor);
        if (sampleRate_ == 48000. && rawColor > 64 &&
            voice.tiNoiseMix == (int(rawColor)-64)/64.) {
            const auto& c = virion_noise_probe::coefficients[rawColor-65];
            const auto value = dsp_lab::runtime::biquadValue<dsp_lab::runtime::BiquadArithmetic::sequential>(
                white, 2*c[0], -2*c[0], 0., -2*(c[0]-c[1]), 0.,
                lane.noiseColorInput, 0., lane.noiseLow, 0.);
            lane.noiseColorInput = white;
            lane.noiseLow = value;
            return value;
        }
'''
            if args.color_model=='high':changed = changed.replace(old, hypothesis + old)
            if args.color_model=='full':
                hypothesis='''        const auto rawColor=unsigned(patch_.tiModulation.noiseColor);
        bool staticColor=true;
        for(auto id:patch_.tiModulation.softDestinations)if(id==83)staticColor=false;
        for(const auto& slot:patch_.tiModulation.slots)if(slot.source)
            for(auto id:slot.destinations)if(id==91)staticColor=false;
        for(unsigned i=0;i<2;++i)if(patch_.tiModulation.lfos[i].destination==91)staticColor=false;
        if(sampleRate_==48000. && rawColor!=64 && staticColor && voice.tiNoiseMix==(int(rawColor)-64)/64.) {
            const auto& c=virion_noise_probe::colorWords[rawColor];
            const bool low=rawColor<64;
            if(low && lane.noiseColorCursor==0)lane.noiseColorHistory.output=c[2];
            const auto input=ti2::filterWord(std::llround(white*140737488355328.));
            const auto output=ti2::research::noiseColorWord(input,c[0],c[1],low,lane.noiseColorHistory);
            lane.noiseColorCursor=(lane.noiseColorCursor+1)&63u;
            return output/8388608.;
        }
'''
                changed=changed.replace(old,hypothesis+old)
                report['native_color_adapter_sha256']=sha256(ROOT/'comparison/reference/noise_color_native_probe.hpp')
            if args.source_units:
                gain_header=ROOT/'include/virion/ti2_section_gain.hpp'
                gain_source=gain_header.read_text()
                marker='} // namespace virion::ti2'
                assert gain_source.count(marker)==1
                extension='''// Original Noise Volume setter, including word-transfer truncation and final /8.
inline std::int32_t oscillatorNoiseCoefficient(const EnvelopeTables& tables,double amount) {
    const auto rawQ16=std::llround(std::clamp(amount,0.,1.)*(127.*65536.));
    const auto coordinate=std::uint32_t((rawQ16*66052+32768)/65536);
    const auto shaped=interpolateEnvelopeWord(tables.sustain,coordinate);
    return std::int32_t((std::int64_t(coordinate)+3*std::int64_t(shaped))/32);
}
class OscillatorNoiseGainMemo {
public:
    double gain(const EnvelopeTables& tables,double amount) {
        if(amount!=amount_) {
            // Same original source-bus unit used by recoveredClassicSample.
            gain_=oscillatorNoiseCoefficient(tables,amount)/1572863.;amount_=amount;
        }
        return gain_;
    }
private:
    double amount_=-1.,gain_=0.;
};
'''
                (overlay/'ti2_section_gain.hpp').write_text(gain_source.replace(marker,extension+marker))
                old='ti2::OscillatorAuxiliaryGainMemo subGainMemo, ringGainMemo, noiseGainMemo;'
                assert changed.count(old)==2
                changed=changed.replace(old,'ti2::OscillatorAuxiliaryGainMemo subGainMemo, ringGainMemo;\n        ti2::OscillatorNoiseGainMemo noiseGainMemo;')
            if args.filter_units:
                changed=changed.replace('Filter::inputWord(', 'filterInputWord(')
                changed=changed.replace('/1048576.0','/filterWordUnit()')
                for i in (1,2):changed=changed.replace(f'lane.filter{i}.process(',f'filterSourceSample(lane.filter{i},')
                marker='    double oscillatorNoise(Lane& lane, const Voice& voice) const {'
                assert changed.count(marker)==1
                helpers='''    double filterWordUnit() const noexcept {
        if(patch_.ti2OscillatorMix && ti2OscillatorsLoaded_ && ti2Oscillators_.hasMix &&
           ti2TablesLoaded_ && patch_.tiModulation.enabled && patch_.ti2LevelCalibration)
            return ti2::classicSourceGains(0,0,0x7fffff,true)[0];
        return 1048576.;
    }
    std::int32_t filterInputWord(double input) const {
        const auto unit=filterWordUnit();
        if(unit==1048576.)return Filter::inputWord(input);
        return std::int32_t(std::llround(bounded(input*unit,-8388608.,8388607.,0.)));
    }
    double filterSourceSample(Filter& filter,double input,FilterMode mode) const {
        if(filter.wordKernel(mode))return filter.processWord(filterInputWord(input),mode)/filterWordUnit();
        return filter.process(input,mode);
    }
'''
                if args.filter_unit_domain=='classic':
                    assert helpers.count('patch_.ti2LevelCalibration')==1
                    helpers=helpers.replace('patch_.ti2LevelCalibration','patch_.ti2ClassicSourceGain')
                changed=changed.replace(marker,helpers+marker)
            (overlay / 'engine.hpp').write_text(changed)
            report['overlay_sha256'] = {p.name: sha256(p) for p in overlay.iterdir()}
            executable = work / 'render-noise-hp'
            command = ['/usr/bin/c++', '-O2', '-std=c++17', '-Wall', '-Wextra', '-Werror', '-pedantic',
                       '-isystem', '/Library/Developer/CommandLineTools/SDKs/MacOSX.sdk/usr/include/c++/v1',
                       '-I'+str(work), '-I'+str(ROOT/'include'), '-I'+str(ROOT/'include/virion'), '-I'+str(get_include()),
                       str(ROOT/'scripts/render_sequence.cpp'), '-o', str(executable)]
            if args.color_model=='full':command[1:1]=['-I'+str(ROOT/'comparison/reference')]
            report['build_command'] = command
            with (work/'build.log').open('w') as log:
                run_case(command, stdout=log, stderr=subprocess.STDOUT, timeout=180, check=True)
            report['binary_sha256'] = sha256(executable)
            report['build_log'] = (work/'build.log').read_text()
            write_json(result, report)
            if args.cohort=='bank':
                assert args.qualified_controls
                qualification=json.loads(args.qualified_controls.read_text())
                assert qualification['completed'] and qualification['scratch_removed']
                assert qualification['overlay_sha256']==report['overlay_sha256']
                assert qualification['binary_sha256']==report['binary_sha256']
                report['controls_qualification_sha256']=sha256(args.qualified_controls)
                write_json(Path(str(executable)+'.json'),report)
                from edm_preset_campaign import measure
                destination=OUT/('noise-bank'+suffix)
                assert not destination.exists()
                measure(1,256,executable,'noise-bank'+suffix,campaign=OUT/'campaign.json',
                        task_directory=ROOT/'private/edm-parity-round5-256/tasks',output_directory=destination)
                measurements=[json.loads(p.read_text()) for p in sorted(destination.glob('*.json'))]
                assert len(measurements)==256 and all(p['valid'] and p['scratch_removed'] for p in measurements)
                report['bank_directory']=str(destination)
            else:
                controls=[sys.executable, ROOT/'comparison/edm_round5_noise_color.py',
                      '--native', executable, '--native-sha256', report['binary_sha256'],
                      '--output', 'noise-hp-prototype-controls'+suffix+'.json', '--source', args.control_source]
                if args.control_colors:controls += ['--colors', *map(str,args.control_colors)]
                if args.control_cutoffs:controls += ['--cutoffs', *map(str,args.control_cutoffs)]
                if args.control_fm_probe:
                    controls += ['--fm-noise-probe', '--fm-source', str(args.control_fm_source),
                                 '--noise-volume', str(args.control_noise_volume)]
                run_case(controls, timeout=900, check=True)
            report['completed'] = True
        except (AssertionError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
            report.update(completed=False, error=str(error),
                          logs={p.name: p.read_text() for p in work.glob('*.log')})
    report['scratch_removed'] = not work.exists()
    write_json(result, report)
    if not report['completed']:
        raise SystemExit(1)


if __name__ == '__main__':
    main()
