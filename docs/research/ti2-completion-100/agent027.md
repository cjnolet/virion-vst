# Agent027: original POSTMIX part volume and Single output words

Actual investigator `/root/agent027_postmix_volume`, exclusive slot-b; baseline
staged tree `64724b1f944130a6040a48645c3516bd7033128e`, above HEAD
`86c8168175c1c34a732f7e26135c4bc843c6597f`. Existing staged changes are preserved.
Only new POSTMIX headers, private resource extractor, original checker, native
tests, observation recipe and this report are added. Engine, Patch, presets,
imports, adapter, effects and build files are unchanged.

## Connected original-word endpoint

`ti2_postmix.hpp` implements original P50503 coefficient routing and P505DC's
64-word audio visits with its actual POSTMIX N5=3. It consumes literal signed24
X1F00/X1F01 memory **after Character and global FX**, and produces the original
32-lane interleaved Y output words. P563CD calls50503 in the Single main graph.
This is not a per-voice amplitude/envelope coefficient or a pre-insert gain.

`ti2_postmix_single.hpp` provides a usable `SingleOwner` coordinator:

1. `initialize(resources,envelopeTables,SingleSnapshot)` accepts the actual
   admitted configuration/performance words and original part-Y address. Only
   admitted allocation/startup calls this initialization; program replay does
   not implicitly erase performance words or POSTMIX histories.
2. `receive(tables,7/11,rawQ16,context)` applies the existing exact admission law,
   including CC7 suppression in bulk context and CC11's bulk substitution127.
3. `patchVolumeCoordinate(tables,optionalRawQ16)` consumes agent026's Engine
   matrix getter directly. An unavailable target invalidates output admission;
   it is not inverted from fitted native gain or reused from a stale target.
4. `processOriginalPostFx(resources,stereoWords,sharedOutput,liveCoefficients)`
   binds the exact part coefficient and master coefficient to the real output
   node. `mainStereoWords` reads its literal main output lanes12/28.
5. The scheduler calls `retire(resources,sharedOutput)` for the original output
   descriptor epoch. Host callback boundaries do not stand in for this service.

The original Engine word-bus integration belongs to agent029/root. Passing the
existing floating post-FX bus through an invented float-to-Q23 conversion is
not admitted. The original path must also omit the existing fitted
`virusPatchVolume` pre-insert gain, CC7 pre-FX compatibility ratio, and duplicate
per-voice PatchVolume multiplication. This patch does not silently activate an
approximation or claim that normal Engine audio already uses this endpoint.

## Arithmetic, routing and state

P50503 uses Y(partY+29) directly as XE when global X46D2B is zero and suppresses
secondary audio. Otherwise it computes XE/XF by signed fractional multiplication
with X(partX+30/31), transferring each to signed24 without rounding. Secondary
L/R are visited only when both global mode and XF are nonzero. Visit order is
primary L, primary R, secondary L, secondary R; overlapping routes therefore
preserve original intermediate saturation.

Output pointers retain bits20/21 notification semantics and bit22 stereo
selection. With bit22 clear, L/R share one descriptor/output lane; set selects
the descriptor at pointer+5 for R. Each descriptor names its callback, output
lane and **live coefficient address**. No unity coefficient is substituted for
an unavailable master/internal-output owner.

P505DC MPYR rounds the product of part and live route coefficients to nearest
even. It writes a saturated history word but retains the extended accumulator
for negation/interpolation, including the (-1)*(-1) endpoint. The sentinel is
-8388608 (P505D0), not zero. Changing targets ramp over exactly64 samples: the
first increment retains the accumulator fraction after division64, subsequent
increments reuse its transferred signed24 high word. The first sample uses the
preceding target. Constant-target paths preserve their extended shift-before-
transfer versus shift-after-product behavior. N5=3 scales the audio product by8.
Output transfers floor and saturate signed24; there is no added limiter.

Overwrite visits use Y(partY+2E..31) history; additive visits use X at the same
addresses. These banks alias for the actual captured Single's external-memory
part allocation, but not for internal synthetic descriptors. State models both
cases explicitly; separate X history requires an actual owner snapshot because
P505D0 initializes only Y. Both policies are instruction-tested. Shared output
descriptor activity determines overwrite/add and must not be stored per voice.

P55293 retirement reloads clear-countdown4 for an active descriptor, resets its
activity, and handles delayed clearing of unused output lanes. It does not
clear the whole output bus on each host callback. The exact retirement service
is included and instruction-tested for seven successive epochs per case.

## Actual Single admission and master ownership

The full calibrated OsTIrus Single probe at both44100 and48000 captured:

| Original field | Observed admitted word / meaning |
| --- | --- |
| X(part+28), X(part+29) | 7F0000 / 7F0000, CC7 and Expression CC11 |
| X(part+2A) | **400000**, configuration Part Volume raw64 |
| Y(part+28) | 500000, this supplied sine recipe's PatchVolume raw80 |
| Y(part+2A), X48101 | 10000 / 10000, both receive gates admitted |
| Y481A6 | 0, normal performance context after Single replay |
| X(part+2E) | 451EC4, main stereo route, bit22 set |
| X46D2B | 0, no secondary output visit |
| X(part+30/31) | 7FFFFF / 0, inactive when mode0 |
| X520B7 | **7D5818**, actual master-volume coefficient |
| X1F04 | 7FFFFF, separately owned internal-output coefficient |

These are qualified configuration snapshots, not arbitrary hardcoded gates.
The coordinator takes them explicitly. A Single512 payload does not encode the
whole performance/configuration state. Field2A is configuration Part Volume:
P504B5 is the MD144 callback, consistent with OsTIrus PART_VOLUME39/MD144.
It is independent of PatchVolume raw91 and MIDI Expression. This corrects the
previous convenient assumption that field2A was127.

Master X520B7 is produced by P520BA/P15A using the private33-word table after
header32 at Y5BBFD. The raw controller is not endpoint-expanded: raw127 selects
table index31 at fraction3/4 and produces7D5818, below the table's last7FFFFF.
`masterVolumeWord` recovers that exact law, including fractional raw Q16.
The live master is therefore not a normalized unity gain. Resources contain the
private original table and route descriptors, never committed payload data.
The version2 parser validates and publishes transactionally.

The main host mapping has static source evidence: firmware vector P38 calls
PD5E, which literally sends output lane12/28 to ESAI0 TX2 in successive stereo
slots. Gearmulator `Audio::processAudioOutputInterleaved` maps TX2 slots0/1 to
its outputs4/5; `DspMultiTI::processAudioTI` maps those to host0/1. Signed24
word-to-float decoding is the emulator's 2^-23 scale. Slave contributions are
added separately by the reference adapter and are not a newly inferred native
route. The qualified Single cohort has POSTMIX records only on DSP0. This does
not establish all physical/USB/slave output equivalence or latency ownership.

## Validation and limits

Predeclared objective: exact original-instruction word equality with ordinary
non-scaling SR, fixed seed270057, actual supplied OS5.1.7 instruction image and
zero error tolerance. Final qualified differential check passes:

- 32768 isolated P505DC visits, directed signed24 endpoints and randomized
  input/destination/coefficient/history words, overwrite/add and constant/ramp.
- 4096 connected P50503 output routes, mono/stereo overlap and secondary visits,
  distinct and shared X/Y histories, notification words, every output lane.
- 2048 of those connected cases begin at actual P504B8 control composition,
  then continue through routing and original output audio.
- 28672 P55293 retirement visits, covering seven sequential epochs per case.
- 65664 P520BA/P15A master lookups, every MIDI integer and fractional Q16 cases.

Total70107264 compared words, maximum error0. The final original run has one
successful MMU mapping. Native C++17 O2 and UBSan pass with
Wall/Wextra/Werror/pedantic, including transactional validation, missing matrix
coordinate rejection, receiver gates, resource parsing, bank aliasing and the
Single coordinator's actual post-FX word endpoint.

Both fullboot rates pass untouched golden/repeat/observed complete-audio byte
equality, all512 initial and final live program readbacks, two MMU mappings and
zero emulator faults per render. Each supplies893 DSP0 records at the original
NOP50520 with **every observed_pc=50521** after local single-instruction
qualification; DSP1 supplies0 POSTMIX records. CC7/CC11 edits to64 and back127
show the actual retained inputs, changed composer values and subsequent target
histories. Global control/admission words agree between the rates; part pointer
addresses and output ring position differ as expected. No host callback count
is claimed as an original sample-retirement clock.

Failures retained separately: initial literal-hex token compile error; sandbox
fallback numerics superseded by the qualified MMU run; a one-second outer
command timeout; missing capture header from an incorrect shared include root;
and an invalid non-NOP observation attempt at50505 (the shared observer admits
NOP sites only). The final50520 probe supersedes those attempts. No failing
case was promoted into the evidence cohort.

Firmware SHA256:
`8e3daea8552f9ecb1b7205bb5f81e7391dcf406e86af81fc7124dba00fb5cd6a`.
Private hashed scalar receipts, reproducible compiler/run recipe and both
fullboot observation receipts reside under campaign root
`private/ti2-completion-100/agent027/`. DSP Lab owns all temporary workspaces,
integer transfer mechanisms, capture and execution. Extracted tables, audio,
traces and executable/object files are removed after retaining scalar evidence.
No full Engine integration, whole-patch parity, complete source/FX ownership,
Multi, external input, device performance or installation is claimed. No
commits, push, installation, devices or child investigators were used.
