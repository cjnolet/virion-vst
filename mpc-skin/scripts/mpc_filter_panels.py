"""Filter settings and response charts shared by MAIN and FILTER."""
import math

from PIL import Image, ImageDraw
import mpc_graphics as graphics
import mpc_native_curves
import mpc_skin_theme as theme
import mpc_extra_panels

DETAIL_PLOT_WIDTH = 576
DETAIL_PLOT_HEIGHT = 192
DETAIL_LINE_WIDTH = 4
RESPONSE_COLOURS = ('#ff304a', '#d5d8dc')
RESPONSE_MIN_HZ = 20
RESPONSE_MAX_HZ = 18000
RESPONSE_FREQUENCY_TICKS = (RESPONSE_MIN_HZ, 50, 100, 200, 500, 1000, 2000, 5000, 10000, RESPONSE_MAX_HZ)
RESPONSE_DECADE_TICKS = (100, 1000, 10000)
LEGACY_FIELDS = frozenset((
    'filterEnvelopeOctaves', 'keyTracking', 'velocityToCutoff',
    'ti2ClassicFilters', 'ti2Serial6', 'ti2ParallelMix', 'analogDriveRaw',
))
SETTINGS_LABELS = ('Per-filter', 'Routing / Voice', 'Envelope')


def response_viewport_height(height, line_width):
    # Keep the envelope geometry intact and clip the stroke at the dB floor.
    return height - line_width // 2 - 2


def draw_response_grid(draw, x, y, width, height, line_width, *, frequency_font=None, db_font=None):
    visible_height = response_viewport_height(height, line_width)
    # Both traces sample the same 20 Hz–18 kHz logarithmic frequency range.
    frequencies = RESPONSE_FREQUENCY_TICKS if frequency_font else RESPONSE_FREQUENCY_TICKS[1:-1]
    span = math.log(RESPONSE_MAX_HZ / RESPONSE_MIN_HZ)
    for hz in frequencies:
        xx = x + round(math.log(hz / RESPONSE_MIN_HZ) / span * (width - 1))
        colour = '#393b40' if hz in RESPONSE_DECADE_TICKS else '#2d2f34'
        draw.line((xx, y, xx, y + visible_height - 1), fill=colour)
        if frequency_font:
            label = f'{hz // 1000}k' if hz >= 1000 else str(hz)
            anchor = 'la' if hz == RESPONSE_MIN_HZ else 'ra' if hz == RESPONSE_MAX_HZ else 'ma'
            draw.text((xx, y + height + 4), label, font=frequency_font, fill='#aeb0b7', anchor=anchor)

    for db in (-48, -24, 0, 24) if db_font else (0,):
        level = (db - graphics.FILTER_DB_MIN) / (graphics.FILTER_DB_MAX - graphics.FILTER_DB_MIN)
        yy = y + math.floor(mpc_native_curves.native_y(level, height))
        draw.line((x, yy, x + width - 1, yy), fill='#62666e' if db == 0 else '#393b40')
        if db_font:
            draw.text((x + 5, yy - 2), f'{db:+d} dB' if db else '0 dB', font=db_font,
                      fill='#d5d8dc' if db == 0 else '#aeb0b7', anchor='ls')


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

# Dual Filters exposes the per-filter controls and ENV exposes filter ADSR.
COMMON_CONTROLS=tuple(pair for pair in (*GROUPS[1],*GROUPS[2][4:]) if pair)
COMMON_ROW_Y=(96,218)


def assets(out,font):
    for state,title in enumerate(SETTINGS_LABELS):
        for on in (False,True):
            im=theme.switch_art((380,48),on);ImageDraw.Draw(im).text((190,24),title.upper(),font=font(18,True),fill='#f4f3ef',anchor='mm');im.save(out/f'filter-settings-{state}-{"on" if on else "off"}.png')


def panel_keys():
    result=[]
    for f in range(2):
        result.extend([f'filter{f+1}Mode','cutoff2Hz' if f else 'cutoffHz','resonance2Q' if f else 'resonanceQ',
                       f'filter{f+1}EnvelopeOctaves',f'filter{f+1}EnvelopePositive',f'filter{f+1}KeyTracking',
                       f'filter{f+1}VelocityEnvelope',f'filter{f+1}VelocityResonance'])
    return result+['oscillatorSectionGain','filterCutoffLink','filter1.graph.offset','filter2OffsetSemitones']


def detail_keys(*,native_tabs=False):
    groups=(COMMON_CONTROLS,) if native_tabs else GROUPS
    return list(dict.fromkeys(pair[0] for group in groups for pair in group if pair))


def q_link_slot(position):
    row,column=divmod(position,4)
    return 13+column-4*row


def q_link_id(position):
    return f'ui.filterCommon.link{q_link_slot(position)}'


def native_q_link_routes():
    for position in range(max(map(len,GROUPS))):
        targets=[group[position] if position<len(group) else None for group in GROUPS]
        yield q_link_id(position),'ui.filter.settings',None,targets,None,-1


def build(c,*,native_tabs=False):
    if c.page['kind']!='filterdetails':return False
    if native_tabs:
        c.draw.rounded_rectangle((24,88,1256,COMMON_ROW_Y[-1]+118),radius=7,fill='#212225',outline='#393b40')
        for position,(identity,title) in enumerate(COMMON_CONTROLS):
            index=c.byid[identity]
            x,y=32+310*(position%4),COMMON_ROW_Y[position//4]
            c.children.append(c.control(index,x,y,288,110,'compact',title))
            c.mapping[f'Q-Link {q_link_slot(position)}']=index
            c.slots.append(dict(index=index,x=x,y=y,w=288,h=110,style='compact',caption=title))
        return True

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
