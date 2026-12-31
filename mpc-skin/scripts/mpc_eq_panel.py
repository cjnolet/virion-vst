"""Native response display and direct manipulation for the three-band EQ."""

import math

import mpc_graphics
import mpc_native_curves
from mpc_extra_panels import EDGE, FX_SWITCH_OFF, FX_SWITCH_ON, MUTED, PANEL, WHITE
from mpc_navigation import put


GRAPH_MIN_HZ = 20
GRAPH_MAX_HZ = 20000
GRAPH_MAX_DB = 36
GRAPH_POINTS = mpc_graphics.EQ_RESPONSE_POINTS
GRAPH_X = 88
GRAPH_Y = 176
GRAPH_H = 258
GRAPH_STEP = 24
GRAPH_W = (GRAPH_POINTS - 1) * GRAPH_STEP + 1
BAND_SELECTOR = 'Local/3/eqBand'
BAND_BUTTONS = ((88, 101), (294, 101), (500, 101))
BAND_BUTTON_IMAGE = 'preset-key-194-60.png'
ENABLE_X, ENABLE_Y = 1138, 107
BANDS = (('Low', 'LOW SHELF', 24, 386, (13, 14)),
         ('Mid', 'MID BELL', 423, 434, (9, 10, 11)),
         ('High', 'HIGH SHELF', 870, 386, (5, 6)))
KEYS = ('effects.eqEnabled',
        'effects.eqLowFrequencyHz', 'effects.eqLowGainDb',
        'effects.eqMidFrequencyHz', 'effects.eqMidGainDb', 'effects.eqMidQ',
        'effects.eqHighFrequencyHz', 'effects.eqHighGainDb')


def frequency_x(hz):
    position = math.log(hz / GRAPH_MIN_HZ) / math.log(GRAPH_MAX_HZ / GRAPH_MIN_HZ)
    return GRAPH_X + round((GRAPH_W - 1) * position)


def gain_y(db):
    return GRAPH_Y + mpc_native_curves.native_y(.5 + db / (2 * GRAPH_MAX_DB), GRAPH_H)


def band_keys(band):
    return f'effects.eq{band}FrequencyHz', f'effects.eq{band}GainDb'


def band_geometry(band, frequency, gain):
    if 'nativeEqualizerAxis' in frequency:
        # The gesture edits the original normalized seven-bit coordinates.
        # Hz positions are display extents, never an inverse DSP conversion.
        low, high = {'Low': (32, 458), 'Mid': (20, 20000), 'High': (1000, 20000)}[band]
        return frequency_x(low), frequency_x(high), int(gain_y(16)), int(gain_y(-16))
    return (frequency_x(frequency['min']), frequency_x(frequency['max']),
            int(gain_y(gain['max'])), int(gain_y(gain['min'])))


def build(c):
    if c.page['kind'] != 'eq':
        return False

    d = c.draw
    ui = c.ui
    neutral = '#303338'
    d.rounded_rectangle((24, 88, 1256, 459), radius=8, fill=PANEL, outline=EDGE)
    d.rounded_rectangle((GRAPH_X, GRAPH_Y, GRAPH_X + GRAPH_W - 1, GRAPH_Y + GRAPH_H - 1),
                        radius=4, fill='#18191d', outline=EDGE)
    for hz in (20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000):
        x = frequency_x(hz)
        d.line((x, GRAPH_Y, x, GRAPH_Y + GRAPH_H - 1), fill=neutral)
        text = f'{hz // 1000}k' if hz >= 1000 else str(hz)
        align = 'lt' if hz == GRAPH_MIN_HZ else 'rt' if hz == GRAPH_MAX_HZ else 'mt'
        d.text((x, 439), text, font=c.font(16), fill=MUTED, anchor=align)
    for db in (36, 24, 12, 0, -12, -24, -36):
        y = int(gain_y(db))
        d.line((GRAPH_X, y, GRAPH_X + GRAPH_W - 1, y), fill='#656970' if db == 0 else neutral)
        d.text((78, y), f'{db:+d} dB' if db else '0 dB', font=c.font(15), fill=MUTED, anchor='rm')
    d.text((720, 130), 'Drag to edit frequency and gain', font=c.font(20), fill=MUTED, anchor='lm')

    levels = [c.byid[f'visual.eq.{point}'] for point in range(GRAPH_POINTS)]
    for point in range(0, GRAPH_POINTS - 1, 3):
        c.children.append(mpc_native_curves.cell(
            ui, c.definitions, f'EQ response {point // 3 + 1}', GRAPH_X + point * GRAPH_STEP, GRAPH_Y,
            GRAPH_STEP, GRAPH_H, levels[point:point + 4], c.byid[mpc_graphics.TIME_KEY], 'ffff304a'))

    active_marker = 'EqBandActiveMarker'
    c.define(active_marker, [], [], background='ffff304a', ignore_mouse=True)
    for position, (band, title, x, width, slots) in enumerate(BANDS):
        select_x, select_y = BAND_BUTTONS[position]
        selector_bounds = f'{select_x} {select_y} 194 60'
        gate = f'IndexedEnabling/{position}/{len(BANDS)}/{BAND_SELECTOR}'
        caption = f'EqBandCaption{band}'
        c.define(caption, [c.label('Caption', band.upper(), '0 0 194 60', 23, 'fff4f3ef',
                                  align='horizontallyCentred verticallyCentred')], [], ignore_mouse=True)
        c.children.append(ui.entry(f'{band} selector caption', caption,
                                  ui.obj(('version', 1), ('handleName', 'Data')),
                                  selector_bounds, 'No', 'Show', 'Always'))
        c.children.append(ui.entry(f'{band} selected marker', active_marker, ui.obj(('version', 1), ('handleName', 'Data')),
                                  f'{select_x + 16} {select_y + 53} 162 3', 'No', 'Hide', 'Always',
                                  remap=[('Data', BAND_SELECTOR)], invalidating=[gate]))
        # The translucent Button owns the entire hit area, including its caption.
        button = ui.button_data(BAND_BUTTON_IMAGE, BAND_BUTTON_IMAGE, position, len(BANDS))
        put(button, 'handleName', BAND_SELECTOR)
        c.children.append(ui.entry(f'Edit {band} band', 'Button', button,
                                  selector_bounds, 'Yes', 'Show', 'Always'))

        freq_key, gain_key = band_keys(band)
        freq = c.params[c.byid[freq_key]]
        gain = c.params[c.byid[gain_key]]
        left, right, top, bottom = band_geometry(band, freq, gain)
        axes = ui.obj(('version', 1), ('xPositionHandle', f'Parameter {c.byid[freq_key]}'),
                      ('yPositionHandle', f'Parameter {c.byid[gain_key]}'), ('image', 'puck-red.png'))
        c.children.append(ui.entry(f'{band} frequency and gain', 'XYPad', axes,
                                  f'{left} {top} {right - left + 1} {bottom - top + 1}',
                                  'No', 'Hide', 'Always', invalidating=[gate]))

        d.rounded_rectangle((x, 472, x + width, 614), radius=8, fill=PANEL, outline=EDGE)
        d.text((x + 14, 490), title, font=c.font(18, True), fill=WHITE, anchor='lm')
        keys = (freq_key, gain_key, 'effects.eqMidQ') if band == 'Mid' else (freq_key, gain_key)
        cell = (width - 24) // len(keys)
        for column, (key, caption, qlink) in enumerate(zip(keys, ('FREQUENCY', 'GAIN', 'Q'), slots)):
            index = c.byid[key]
            cx = x + 12 + column * cell
            c.children.append(c.control(index, cx, 506, cell, 100, 'sourceRow', caption, flat_readout=True))
            c.slots.append(dict(index=index, x=cx, y=506, w=cell, h=100, style='sourceRow', caption=caption))
            c.mapping[f'Q-Link {qlink}'] = index
        c.rects.append(f'{x + 8} 502 {width - 16} 108')

    enabled = c.byid['effects.eqEnabled']
    switch = ui.entry('toggle', 'Button', ui.button_data(FX_SWITCH_ON, FX_SWITCH_OFF, 1, 1),
                      '0 0 100 48', 'No', 'Show', 'Always')
    c.define('EqEnabledSwitch', [switch], [ui.action('Mouse Down', 'Q-Link', 'Data'),
                                          ui.action('Enter Pressed', 'Toggle Switch', 'Data')])
    c.children.append(ui.entry('EQ On', 'EqEnabledSwitch', ui.obj(('version', 1), ('handleName', 'Data')),
                              f'{ENABLE_X} {ENABLE_Y} 100 48', 'Yes', 'Hide', 'Always',
                              remap=[('Data', f'Parameter {enabled}')]))
    c.slots.append(dict(index=enabled, x=ENABLE_X, y=ENABLE_Y, w=100, h=48, style='fxswitch'))
    c.mapping['Q-Link 1'] = enabled
    c.rects.append(f'{ENABLE_X - 4} {ENABLE_Y - 4} 108 56')
    return True


def render(c):
    d = c.draw
    points = [(GRAPH_X + point * GRAPH_STEP,
               GRAPH_Y + mpc_native_curves.native_y(c.params[c.byid[f'visual.eq.{point}']]['default'], GRAPH_H))
              for point in range(GRAPH_POINTS)]
    d.line(points, fill='#ff304a', width=4)
    for position, (band, *_rest) in enumerate(BANDS):
        x, y = BAND_BUTTONS[position]
        c.paste(c.image, BAND_BUTTON_IMAGE, x, y)
        d.text((x + 97, y + 30), band.upper(), font=c.font(23), fill=WHITE, anchor='mm')
        if position == 0:
            d.rectangle((x + 16, y + 53, x + 177, y + 55), fill='#ff304a')
    freq_key, gain_key = band_keys('Low')
    frequency, gain = c.params[c.byid[freq_key]], c.params[c.byid[gain_key]]
    if 'nativeEqualizerAxis' in frequency:
        left, right, top, bottom = band_geometry('Low', frequency, gain)
        x = left + (right-left)*frequency['default']/127
        y = bottom + (top-bottom)*gain['default']/127
    else:
        x = frequency_x(frequency['default'])
        y = gain_y(gain['default'])
    d.ellipse((x - 9, y - 9, x + 9, y + 9), fill='#ff304a', outline=WHITE, width=2)
    enabled = c.params[c.byid['effects.eqEnabled']]['default']
    c.paste(c.image, FX_SWITCH_ON if enabled else FX_SWITCH_OFF, ENABLE_X, ENABLE_Y)
