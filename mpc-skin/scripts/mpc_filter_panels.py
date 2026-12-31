"""Filter settings and response charts shared by MAIN and FILTER."""
from PIL import Image, ImageDraw
from mpc_parameter_catalog import FILTER_ENVELOPE_AMOUNT_CONTROLS
import mpc_native_curves
from mpc_graphics import FILTER_POINTS, NATIVE_FILTER_DENSE_START
import mpc_skin_theme as theme

# The legacy plot ends at x=576. Both plots leave room for the endpoint stroke.
DETAIL_PLOT_WIDTH = 578
DETAIL_PLOT_HEIGHT = 192
DETAIL_LINE_WIDTH = 4
NATIVE_PANEL_WIDTH = 500
NATIVE_PLOT_WIDTH = FILTER_POINTS * 3 // 2 + 2
COMMON_PANEL = (536, 88, 208, 528)
RESPONSE_COLOURS = ('#ff304a', '#d5d8dc')
# In FilterVisualResponse.hpp order: ordinary shapes and Analog taps,
# followed by the extra cascaded shapes and the unavailable model.
RESPONSE_SLOPES = ('12 dB/oct', '24 dB/oct', '12 dB/oct', '24 dB/oct',
                   '6 dB/oct per side', '1 stage', 'Flat',
                   '6 dB/oct', '12 dB/oct', '18 dB/oct', '24 dB/oct',
                   '12 dB/oct per side', '2 stages', 'Unavailable')
LEGACY_FIELDS = frozenset((
    'filterEnvelopeOctaves', 'keyTracking', 'velocityToCutoff',
    'ti2ClassicFilters', 'ti2Serial6', 'ti2ParallelMix', 'analogDriveRaw',
))
SETTINGS_LABELS = ('Per-filter', 'Routing / Voice', 'Envelope')


def response_viewport_height(height, line_width):
    # Keep the envelope geometry intact and clip the stroke at the dB floor.
    return height - line_width // 2 - 2


def filter_panel_x(channel, *, native_tabs):
    return 24+channel*(732 if native_tabs else 628)


def detail_plot_bounds(channel, *, native_tabs):
    x=filter_panel_x(channel,native_tabs=native_tabs)
    if native_tabs:
        return x+(NATIVE_PANEL_WIDTH-NATIVE_PLOT_WIDTH)//2,144,NATIVE_PLOT_WIDTH,DETAIL_PLOT_HEIGHT
    return x+14,144,DETAIL_PLOT_WIDTH,DETAIL_PLOT_HEIGHT


def detail_plot_offset(point, *, native_tabs):
    if not native_tabs:
        return point*2
    if point<NATIVE_FILTER_DENSE_START:
        return point*3//2
    # The native Pitch cell has three equal integer-pixel intervals. Use
    # alternating 1px and 2px intervals in dense cells and meet the shared
    # preview frequency axis exactly at every six-sample anchor.
    group,offset=divmod(point-NATIVE_FILTER_DENSE_START,6)
    return NATIVE_FILTER_DENSE_START*3//2+group*9+(0,1,2,3,5,7)[offset]


def render_response(image, x, y, width, height, samples, colour, line_width):
    trace = Image.new('RGBA', (width, response_viewport_height(height, line_width)))
    points = [(offset, mpc_native_curves.native_y(level, height)) for offset, level in samples]
    ImageDraw.Draw(trace).line(points, fill=colour, width=line_width, joint='curve')
    image.paste(trace, (x, y), trace)


GROUPS=[
    [('filter1EnvelopePositive','F1 ENV POLARITY'),('filter1VelocityEnvelope','F1 VEL > ENV'),('filter1VelocityResonance','F1 VEL > RES'),None,
     ('filter2EnvelopePositive','F2 ENV POLARITY'),('filter2VelocityEnvelope','F2 VEL > ENV'),('filter2VelocityResonance','F2 VEL > RES'),None],
    [('filterRouting','ROUTING'),('filterBalance','FILTER BALANCE'),('filterCutoffLink','CUTOFF LINK'),None,
     ('filterKeytrackBase','KEYFOLLOW BASE'),('filterSaturation','SATURATION CURVE'),None,('tiModulation.filterFmDepth','FILTER ENVELOPE > FM')],
    [('filterEnvelope.attack','ENV ATTACK'),('filterEnvelope.decay','ENV DECAY'),('filterEnvelope.sustain','ENV SUSTAIN'),('filterEnvelope.release','ENV RELEASE'),
     ('filterEnvelopeSlope','SUSTAIN SLOPE'),None,None,None,None,None,('pan','PANORAMA')]
]

COMMON_CONTROLS=(
    ('filterBalance','Balance',138,'sourceRow',11),
    ('filterSaturation','Saturation',260,'compact',None),
    ('filterRouting','Routing',356,'compact',None),
    ('filterKeytrackBase','Keyfollow Base',452,'sourceRow',12),
)


def assets(out,font):
    for state,title in enumerate(SETTINGS_LABELS):
        for on in (False,True):
            im=theme.switch_art((380,48),on);ImageDraw.Draw(im).text((190,24),title.upper(),font=font(18,True),fill='#f4f3ef',anchor='mm');im.save(out/f'filter-settings-{state}-{"on" if on else "off"}.png')


def panel_keys(*,native_tabs=False):
    result=[]
    for f in range(2):
        result.extend([f'filter{f+1}Mode','cutoff2Hz' if f else 'cutoffHz','resonance2Q' if f else 'resonanceQ'])
        result.extend([FILTER_ENVELOPE_AMOUNT_CONTROLS[f]] if native_tabs else
                      [f'filter{f+1}EnvelopeOctaves',f'filter{f+1}EnvelopePositive'])
        result.extend([f'filter{f+1}KeyTracking',f'filter{f+1}VelocityEnvelope',f'filter{f+1}VelocityResonance'])
    if native_tabs:
        result.extend(identity for identity,_,_,_,_ in COMMON_CONTROLS)
    return result+['oscillatorSectionGain','filterCutoffLink','filter1.graph.offset','filter2OffsetSemitones']


def detail_keys():
    return list(dict.fromkeys(pair[0] for group in GROUPS for pair in group if pair))


def q_link_slot(position):
    row,column=divmod(position,4)
    return 13+column-4*row


def q_link_id(position):
    return f'ui.filterCommon.link{q_link_slot(position)}'


def native_q_link_routes():
    for position in range(max(map(len,GROUPS))):
        targets=[group[position] if position<len(group) else None for group in GROUPS]
        yield q_link_id(position),'ui.filter.settings',None,targets,None,-1


def build_common(draw,font,byid,control,children,slots,mapping):
    x,y,width,height=COMMON_PANEL
    draw.rounded_rectangle((x,y,x+width,y+height),radius=8,fill='#212225',outline='#393b40')
    draw.text((x+width//2,111),'COMMON',font=font(21,True),fill='#f4f3ef',anchor='mm')
    for identity,title,top,style,qlink in COMMON_CONTROLS:
        index=byid[identity]
        left,inner_width=x+12,width-24
        control_height=110 if style=='sourceRow' else 84
        children.append(control(index,left,top,inner_width,control_height,style,title,screen_link=qlink is not None))
        slots.append(dict(index=index,x=left,y=top,w=inner_width,h=control_height,style=style,caption=title))
        if qlink is not None:
            mapping[f'Q-Link {qlink}']=index


def build(c):
    if c.page['kind']!='filterdetails':return False
    ui=c.ui;handle=f"Parameter {c.byid['ui.filter.settings']}"
    c.draw.rounded_rectangle((24,150,1256,580),radius=7,fill='#212225',outline='#393b40')
    for state,title in enumerate(SETTINGS_LABELS):
        c.children.append(ui.entry(title.upper(),'Button',ui.button_data(f'filter-settings-{state}-on.png',f'filter-settings-{state}-off.png',state,len(SETTINGS_LABELS)),f'{32+416*state} 90 380 48','Yes','Show','Always',remap=[('Data',handle)]))
    for state,group in enumerate(GROUPS):
        children=[]
        for pos,pair in enumerate(group):
            if pair is None:continue
            identity,title=pair;index=c.byid[identity];x=32+310*(pos%4);y=180+122*(pos//4)
            children.append(c.control(index,x,y,288,110,'compact',title))
            c.slots.append(dict(index=index,x=x,y=y,w=288,h=110,style='compact',caption=title,detail_state=state))
        note=['Independent envelope polarity and velocity depths for each filter.',
              'Saturation uses TI2 tables; Oscillator Volume controls drive. Envelope > FM affects oscillator FM.',
              'Sustain slope uses the TI2 filter envelope.'][state]
        children.append(c.label('support note',note,'40 554 1192 24',14,'ffb8bac0'))
        name=f'FilterSettingsState{state}';c.define(name,children,[])
        c.children.append(ui.entry(name,name,ui.obj(('version',1),('handleName','Data')),'0 0 1280 628','Children','Hide','Always',invalidating=[f'IndexedEnabling/{state}/3/{handle}']))
    return True
