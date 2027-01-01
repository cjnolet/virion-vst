"""Native Main-page oscillator, filter, envelope and TI Soft Knob sections."""
from copy import deepcopy

import mpc_extra_panels
import mpc_browser_preview
import mpc_filter_panels
import mpc_graphics as graphics
import mpc_native_curves
import mpc_osc_overview


FILTER_POINTS = range(0, graphics.FILTER_POINTS + 1, 12)
PLOT_WIDTH = 241
PLOT_HEIGHT = 56
FILTER_LINE_WIDTH = 2
PLOT_Y = 466
FILTER_X = (356, 626)
FILTER_TYPE_RIGHT = 252
FILTER_TYPE_WIDTH = 127
FILTER_TYPE_SIZE = 16
FILTER_CONTROL_Y = PLOT_Y + PLOT_HEIGHT + 2
FILTER_CONTROL_WIDTH = 130
FILTER_CONTROL_HEIGHT = 96
ENV_X = 896
ENV_WIDTH = 360
PANEL_Y = 433
PANEL_BOTTOM = 619
ENV_PANEL_STEP = 96
ENV_PLOT_INSET = 36
ENV_PLOT_HEIGHT = 50
SOFT_NAME_Y = 466
SOFT_DIAL_Y = 501
SOFT_VALUE_Y = 578
SOFT_LABEL_WIDTH = 102
SOFT_NAME_SIZE = 18
SOFT_VALUE_SIZE = 21


def envelope_preview_points(bounds, stages, slope=64):
    """Illustrative normalized stage geometry, including the sustain interval."""
    left,top,width,height=bounds
    attack,decay,sustain,release=stages
    sustain_time=.5 if slope==64 else slope/127 if slope<64 else 1-slope/127
    durations=(max(.04,attack),max(.04,decay),max(.04,sustain_time),max(.04,release))
    endpoint=sustain if slope==64 else 0 if slope<64 else 1
    levels=(0,1,sustain,endpoint,0)
    positions=[0]
    for duration in durations:positions.append(positions[-1]+duration)
    return [(left+2+round((width-4)*time/positions[-1]),
             top+height-3-round(level*(height-6))) for time,level in zip(positions,levels)]


def envelope_data(ui, byid, prefix, title, *, read_only=False, handles=None):
    env = ui.obj(
        ('version', 1), ('envelopeType', 'ADSR'), ('envelopeStyle', 'WithoutHeader'),
        ('envelopeName', title), ('backgroundColour', 'ff111213'), ('scaleColour', '00000000'),
        ('lineColour', 'ffed2443'), ('fillColour', '35ed2443'), ('highlightColour', 'ffffffff'),
        ('lineWidth', 2 if read_only else 5), ('handleWidth', 1 if read_only else 24),
        ('handleHeight', 1 if read_only else 24), ('handleShape', 'Circle'),
        ('handleLineWidth', 0 if read_only else 2), ('handleLineColour', 'ffffffff'),
        ('handleFillColour', '00000000' if read_only else 'ff212225'),
        ('handleTextColour', '00000000' if read_only else 'ffffffff'),
        ('handleLineWidthOnPressed', 2), ('handleLineColourOnPressed', 'ffffffff'),
        ('handleFillColourOnPressed', 'ffed2443'), ('handleTextColourOnPressed', 'ffffffff'),
        ('handleArrowLineColourOnPressed', 'ffffffff'), ('handleArrowFillColourOnPressed', 'ffed2443'))
    for stage in ('attack', 'decay', 'sustain', 'release'):
        env.append((stage + 'Handle', handles[stage] if handles else f'Parameter {byid[prefix + "." + stage]}'))
    for stage in ('attack', 'decay', 'release'):
        env.append((stage + 'ShapeHandle', 'Invalid'))
    env.extend([('forceHideShapeHandles', True), ('forceCurveShape', .5), ('curveType', 'Quadratic')])
    return env


def envelope_component(ui,definitions,byid,prefix,title,bounds,*,read_only=False):
    """Shared ADSR/ADSSR schematic; raw TI slope 64 holds, below falls, above rises.

    Pitch supplies the extra level before release that native ADSR lacks.
    Its third interval depicts sustain movement, not a delay before movement.
    Times use the host's normalized schematic scale, not seconds.
    """
    _,_,width,height=map(int,bounds.split())
    has_slope=prefix in ('amplitude','filterEnvelope')
    key=f'SharedADSREnvelope_{int(read_only)}'+('_Slope' if has_slope else '')
    stages=('attack','decay','sustain','release')
    handles={stage:'Envelope'+stage.title() for stage in stages}
    if not any(next(value for field,value in item if field=='key')==key for item in definitions):
        data=envelope_data(ui,byid,prefix,'',read_only=read_only,handles=handles)
        nodes=[]
        for mode in (('hold','fall','rise') if has_slope else ('hold',)):
            drawing=deepcopy(data)
            if mode!='hold':
                # Pitch: level1 --delay--> level2 --attack--> level3
                #        --decay--> sustain --release--> level5.
                drawing[:]=[(field,value) for field,value in drawing
                            if field not in tuple(stage+'Handle' for stage in stages)
                            and not field.endswith('ShapeHandle')]
                drawing[:]=[(field,'Pitch' if field=='envelopeType' else value) for field,value in drawing]
                drawing.extend([
                    ('pitchEnvelopeLevel1Handle',mpc_native_curves.fixed(0)),
                    ('pitchEnvelopeDelayHandle',handles['attack']),
                    ('pitchEnvelopeLevel2Handle',mpc_native_curves.fixed(1)),
                    ('pitchEnvelopeAttackHandle',handles['decay']),
                    ('pitchEnvelopeLevel3Handle',handles['sustain']),
                    ('pitchEnvelopeDecayHandle','EnvelopeSlope' if mode=='fall' else 'Invert/EnvelopeSlope'),
                    ('pitchEnvelopeSustainHandle',mpc_native_curves.fixed(0 if mode=='fall' else 1)),
                    ('pitchEnvelopeReleaseHandle',handles['release']),
                    ('pitchEnvelopeLevel5Handle',mpc_native_curves.fixed(0))])
                options=[pair for pair in drawing if pair[0] in ('forceHideShapeHandles','forceCurveShape','curveType')]
                drawing[:]=[pair for pair in drawing if pair not in options]+options
            node=ui.entry('Shared envelope '+mode,'Envelope',drawing,f'0 0 {width} {height}','No','Show','Always')
            area=next(value for field,value in node if field=='bounds')
            area[:]=ui.Obj([(field,'Relative' if field=='boundsType' else value)
                           for field,value in area if field!='bounds']+
                          [('relativeBounds','0, 0, parent.width, parent.height')])
            if has_slope:
                gate={'hold':'IndexedEnabling/64/128/',
                      'fall':'RangedEnabling/0/63/128/',
                      'rise':'RangedEnabling/65/127/128/'}[mode]
                mpc_extra_panels.when(node,gate+'EnvelopeSlope',ui)
            nodes.append(node)
        definitions.append(ui.obj(('key',key),('value',ui.component_definition([], nodes, '00000000',ignore_mouse=read_only))))
    remap=[('Data',mpc_native_curves.FIXED_TIME)]+[(handles[stage],f'Parameter {byid[prefix+"."+stage]}') for stage in stages]
    if prefix in ('amplitude','filterEnvelope'):
        slope='ti2Amplitude3' if prefix=='amplitude' else 'filterEnvelopeSlope'
        remap.append(('EnvelopeSlope',f'Parameter {byid[slope]}'))
    return ui.entry(title,key,ui.obj(('version',1),('handleName','Data')),bounds,'No','Show','Always',remap=remap)


def build(c, *, native_tabs):
    b = c.byid
    ui = c.ui
    d = c.draw
    start = len(c.children)
    mpc_osc_overview.build(c, native_tables=True)

    def panel(x, width, title):
        d.rounded_rectangle((x, PANEL_Y, x + width, PANEL_BOTTOM), radius=6, fill='#212225')
        d.text((x + 12, PANEL_Y + 16), title, font=c.font(22, True), fill='#f4f3ef', anchor='lm')

    panel(24, 322, 'SOFT KNOBS')
    first_soft_qlink = 1 if native_tabs else 9
    soft_dials = []
    for slot in range(3):
        dial = b[f'ui.qlink.{8 + slot}']
        caption = b[f'ui.qlink.{slot}']
        key = f'TISoftKnob{slot}'
        # Reuse the old page-proxy handles for the dial, caption and readout.
        x = 32 + SOFT_LABEL_WIDTH * slot
        d.rounded_rectangle((x + 1, SOFT_NAME_Y, x + SOFT_LABEL_WIDTH - 2, SOFT_NAME_Y + 31),
                            radius=3, fill='#2b2d32')
        caption_style=dict(kind='Value',align='horizontallyCentred verticallyCentred')
        name = c.label('Soft knob assignment', None, f'0 0 {SOFT_LABEL_WIDTH} 32',
                       SOFT_NAME_SIZE, 'fff4f3ef', **caption_style)
        data = next(value for field, value in next(v for k, v in name if k == 'componentData') if field == 'data')
        data[:] = ui.Obj([(field, f'Parameter {caption}' if field == 'handleName' else value)
                          for field, value in data])
        c.children.append(ui.entry(f'Soft Knob {slot + 1} label','Label',deepcopy(data),
                                   f'{x} {SOFT_NAME_Y} {SOFT_LABEL_WIDTH} 32','No','Show','Always'))
        rotary = ui.entry('Soft knob', 'Knob', ui.knob_filmstrip_data('knob-64-uni.png', 127),
                          '19 3 64 64', 'No', 'Show', 'Always')
        readout = c.label('Soft knob value', None, f'{x} {SOFT_VALUE_Y} {SOFT_LABEL_WIDTH} 34', SOFT_VALUE_SIZE,
                          'fff4f3ef', **caption_style, value_parameter=b[f'ui.qlink.{4 + slot}'])
        c.define(key, [rotary], ui.control_actions('knob overlay'))
        c.children.append(readout)
        dial_entry = ui.entry(f'Soft Knob {slot + 1}', key, ui.obj(('version', 1), ('handleName', 'Data')),
            f'{x} {SOFT_DIAL_Y} {SOFT_LABEL_WIDTH} 73', 'Yes', 'Hide', 'Always', remap=[('Data', f'Parameter {dial}')])
        c.children.append(dial_entry)
        soft_dials.append(dial_entry)
        c.mapping[f'Q-Link {first_soft_qlink + slot}'] = dial

    for f, x in enumerate(FILTER_X):
        panel(x, 260, f'FILTER {f + 1}')
        mode = b[f'filter{f + 1}Mode']
        c.children.append(c.label(f'Filter {f + 1} type', None,
            f'{x + FILTER_TYPE_RIGHT - FILTER_TYPE_WIDTH} {PANEL_Y} {FILTER_TYPE_WIDTH} 32',
            FILTER_TYPE_SIZE, 'ffaeb0b7', kind='Value', align='right verticallyCentred', value_parameter=mode))
        graph_x = x + 10
        d.rounded_rectangle((graph_x, PLOT_Y, graph_x + PLOT_WIDTH, PLOT_Y + PLOT_HEIGHT),
                            radius=3, fill='#18191d')
        visible_height = mpc_filter_panels.response_viewport_height(PLOT_HEIGHT, FILTER_LINE_WIDTH)
        for layer, bank in enumerate((None, 0, 1)):
            curves = []
            for point in FILTER_POINTS[::3][:-1]:
                # Same visible snapshot bank as the large Filters page.
                levels = [b[graphics.native_filter_preview_key(bank, f, p)] if bank is not None else
                          b[graphics.key(0, 'filter', f, p) if p < graphics.FILTER_POINTS else
                            graphics.end_key('filter', f)]
                          for p in range(point, point + 37, 12)]
                colour = 'ff' + mpc_filter_panels.RESPONSE_COLOURS[f][1:]
                curves.append(mpc_native_curves.cell(ui, c.definitions, f'Main Filter {f + 1} curve {point}',
                    point * 5 // 6, 0, 10, PLOT_HEIGHT, levels, b[graphics.TIME_KEY], colour,
                    line_width=FILTER_LINE_WIDTH))
            key = f'MainFilterResponse{f}_{layer}'
            available = b[f'visual.filter{f}.available']
            c.definitions.append(ui.obj(('key', key), ('value',
                ui.component_definition([], curves, '00000000', ignore_mouse=True))))
            c.children.append(ui.entry(f'Main Filter {f + 1} response', key, ui.obj(('version', 1), ('handleName', 'Data')),
                f'{graph_x} {PLOT_Y} {PLOT_WIDTH} {visible_height}', 'No', 'Show', 'Always',
                invalidating=[f'IndexedEnabling/1/2/Parameter {available}',
                              f'IndexedEnabling/{layer}/3/Parameter {b["visual.filter.frame"]}']))
        for col, (identity, title) in enumerate((
            ('cutoff2Hz' if f else 'cutoffHz', 'CUTOFF'),
            ('resonance2Q' if f else 'resonanceQ', 'RESONANCE'),
        )):
            index = b[identity]
            xx = x + FILTER_CONTROL_WIDTH * col
            bounds = (xx, FILTER_CONTROL_Y, FILTER_CONTROL_WIDTH, FILTER_CONTROL_HEIGHT)
            if f and col == 0:
                proxy = b['ui.filter2.cutoffOrOffset']
                caption = b['ui.filter2.cutoffOrOffset.caption']
                c.children.append(c.control(proxy, *bounds, 'mainCompactShared', caption))
                for target, title, linked in ((index, 'CUTOFF', 0), (b['filter1.graph.offset'], 'OFFSET', 1)):
                    c.slots.append(dict(index=target, x=xx, y=FILTER_CONTROL_Y,
                                        w=FILTER_CONTROL_WIDTH, h=FILTER_CONTROL_HEIGHT, style='mainCompact',
                                        caption=title, link_state=linked, component_index=proxy))
                index = proxy
            else:
                c.children.append(c.control(index, *bounds, 'mainCompact', title))
                c.slots.append(dict(index=index, x=xx, y=FILTER_CONTROL_Y,
                                    w=FILTER_CONTROL_WIDTH, h=FILTER_CONTROL_HEIGHT, style='mainCompact', caption=title))
            c.mapping[f'Q-Link {13 + 2 * f + col}'] = index

    for row, (prefix, title) in enumerate((('amplitude', 'AMP ENVELOPE'), ('filterEnvelope', 'FILTER ENVELOPE'))):
        top = PANEL_Y + ENV_PANEL_STEP * row
        d.rounded_rectangle((ENV_X, top, ENV_X + ENV_WIDTH, top + ENV_PANEL_STEP - 6),
                            radius=6, fill='#212225')
        d.text((ENV_X + 12, top + 16), title, font=c.font(21, True), fill='#f4f3ef', anchor='lm')
        bounds = f'{ENV_X + 10} {top + ENV_PLOT_INSET} {ENV_WIDTH - 20} {ENV_PLOT_HEIGHT}'
        c.children.append(envelope_component(ui,c.definitions,b,prefix,title,bounds,read_only=True))
        c.children.append(c.graph_shield(title + ' read only', bounds))

    # The opaque list covers the dials, but its bank action still needs their
    # real bindings. An unassigned Soft Knob remains a no-op in the adapter.
    overlays=('ui.presets.open','ui.presets.categoriesOpen')
    for node in c.children[start:]:
        if node not in soft_dials:
            for overlay in overlays:
                mpc_extra_panels.when(node,f'IndexedEnabling/0/2/Parameter {b[overlay]}',ui)
    mpc_extra_panels.browser(c)


def render(c):
    mpc_browser_preview.render_category_trigger(c)
    for _,command,x,_ in mpc_extra_panels.PRESET_STEPPERS:
        c.paste(c.image,f'preset-step-{command}.png',x,88)
    favorite=c.params[c.byid['visual.browserFavorite']]['default']>=.5
    c.paste(c.image,mpc_extra_panels.preset_favorite_face(favorite),mpc_extra_panels.PRESET_FAVORITE_X,88)
    mpc_osc_overview.render(c)
    for f, x in enumerate(FILTER_X):
        mode = c.params[c.byid[f'filter{f + 1}Mode']]
        c.draw.text((x + FILTER_TYPE_RIGHT, PANEL_Y + 16), c.value(mode),
                    font=c.font(FILTER_TYPE_SIZE), fill='#aeb0b7', anchor='rm')
        if not c.params[c.byid[f'visual.filter{f}.available']]['default']:
            continue
        samples = []
        for point in FILTER_POINTS:
            identity = (graphics.key(0, 'filter', f, point) if point < graphics.FILTER_POINTS
                        else graphics.end_key('filter', f))
            level = c.norm(c.params[c.byid[identity]])
            samples.append((point * 5 // 6, level))
        mpc_filter_panels.render_response(c.image, x + 10, PLOT_Y, PLOT_WIDTH, PLOT_HEIGHT,
            samples, mpc_filter_panels.RESPONSE_COLOURS[f], FILTER_LINE_WIDTH)
    for row, prefix in enumerate(('amplitude', 'filterEnvelope')):
        top = PANEL_Y + ENV_PANEL_STEP * row + ENV_PLOT_INSET
        left, width, height = ENV_X + 10, ENV_WIDTH - 20, ENV_PLOT_HEIGHT
        c.draw.rectangle((left, top, left + width, top + height), fill='#111213')
        attack, decay, sustain, release = [c.norm(c.params[c.byid[f'{prefix}.{stage}']])
                                          for stage in ('attack', 'decay', 'sustain', 'release')]
        slope_key='ti2Amplitude3' if prefix=='amplitude' else 'filterEnvelopeSlope'
        slope=round(c.params[c.byid[slope_key]]['default'])
        points=envelope_preview_points((left,top,width,height),(attack,decay,sustain,release),slope)
        c.draw.polygon(points, fill='#45202b')
        c.draw.line(points, fill='#ed2443', width=2)
    for slot in range(3):
        assignment = c.actual.get('soft_knobs', [])
        current = assignment[slot] if slot < len(assignment) else {}
        x = 32 + SOFT_LABEL_WIDTH * slot + SOFT_LABEL_WIDTH // 2
        name_font = c.font(SOFT_NAME_SIZE)
        name = current.get('label', 'Off')
        while c.draw.textlength(name, font=name_font) > SOFT_LABEL_WIDTH - 4:
            name = name[:-2] + '…'
        c.draw.text((x, SOFT_NAME_Y + 16), name, font=name_font, fill='#f4f3ef', anchor='mm')
        c.paste(c.image, 'knob-64-uni.png', x - 32, SOFT_DIAL_Y + 3,
                current.get('normal', 0) if current.get('available') else 0)
        c.draw.text((x, SOFT_VALUE_Y + 17), current.get('value', ''), font=c.font(SOFT_VALUE_SIZE),
                    fill='#f4f3ef', anchor='mm')
