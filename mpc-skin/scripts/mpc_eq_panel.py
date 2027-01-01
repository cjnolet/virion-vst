"""Native response display and direct manipulation for the three-band EQ."""

import math

from PIL import Image, ImageDraw
import mpc_graphics
import mpc_native_curves
from mpc_extra_panels import EDGE, FX_SWITCH_OFF, FX_SWITCH_ON, MUTED, PANEL, WHITE, when
from mpc_navigation import get, put


GRAPH_MIN_HZ = 20
GRAPH_MAX_HZ = 20000
GRAPH_MAX_DB = 36
GRAPH_POINTS = mpc_graphics.EQ_RESPONSE_POINTS
GRAPH_X = 88
GRAPH_Y = 176
GRAPH_H = 136
GRAPH_STEP = 24
GRAPH_W = (GRAPH_POINTS - 1) * GRAPH_STEP + 1
BAND_SELECTOR = 'Local/3/eqBand'
BAND_BUTTONS = ((88, 101), (328, 101), (568, 101))
BAND_BUTTON_IMAGE = 'preset-key-112-60.png'
BAND_COLOURS = ('#ff647a', '#ffca68', '#8ed6e8')
BAND_TOGGLE_QLINKS = (15, 12, 7)
ENABLE_X, ENABLE_Y = 1138, 107
BANDS = (('Low', 'LOW SHELF', 24, 344, (13, 14)),
         ('Mid', 'MID BELL', 380, 520, (9, 10, 11)),
         ('High', 'HIGH SHELF', 912, 344, (5, 6)))
BAND_PANEL_Y = 352
BAND_CONTROL_Y = 392
CONTROL_WIDTH = 168
CAPTION_HEIGHT = 36
CAPTION_SIZE = 30
DIAL_SIZE = 156
VALUE_Y = CAPTION_HEIGHT + DIAL_SIZE + 2
VALUE_HEIGHT = 34
VALUE_SIZE = 30
BAND_CONTROL_HEIGHT = VALUE_Y + VALUE_HEIGHT
BAND_ENABLE_KEYS = tuple(f'effects.eq{band}Enabled' for band, *_ in BANDS)
KEYS = ('effects.eqEnabled', *BAND_ENABLE_KEYS,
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


def puck_asset(band):
    return f'eq-puck-{band.lower()}.png'


def assets(out):
    for (band, *_), colour in zip(BANDS, BAND_COLOURS):
        image = Image.new('RGBA', (24, 24))
        ImageDraw.Draw(image).ellipse((2, 2, 21, 21), fill=colour, outline=WHITE, width=2)
        image.save(out / puck_asset(band), optimize=True)


def build(c):
    if c.page['kind'] != 'eq':
        return False

    d = c.draw
    ui = c.ui
    neutral = '#303338'
    master_enabled = c.byid['effects.eqEnabled']
    master_gate = f'IndexedEnabling/1/2/Parameter {master_enabled}'
    d.rounded_rectangle((24, 88, 1256, BAND_PANEL_Y - 6), radius=8, fill=PANEL, outline=EDGE)
    d.rounded_rectangle((GRAPH_X, GRAPH_Y, GRAPH_X + GRAPH_W - 1, GRAPH_Y + GRAPH_H - 1),
                        radius=4, fill='#18191d', outline=EDGE)
    for hz in (20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000):
        x = frequency_x(hz)
        d.line((x, GRAPH_Y, x, GRAPH_Y + GRAPH_H - 1), fill=neutral)
        text = f'{hz // 1000}k' if hz >= 1000 else str(hz)
        align = 'lt' if hz == GRAPH_MIN_HZ else 'rt' if hz == GRAPH_MAX_HZ else 'mt'
        d.text((x, GRAPH_Y + GRAPH_H + 6), text, font=c.font(20), fill=MUTED, anchor=align)
    for db in (36, 24, 12, 0, -12, -24, -36):
        y = int(gain_y(db))
        d.line((GRAPH_X, y, GRAPH_X + GRAPH_W - 1, y), fill='#656970' if db == 0 else neutral)
        d.text((78, y), f'{db:+d} dB' if db else '0 dB', font=c.font(18), fill=MUTED, anchor='rm')
    d.text((816, 130), 'Select a band, then drag', font=c.font(24), fill=MUTED, anchor='lm')

    levels = [c.byid[f'visual.eq.{point}'] for point in range(GRAPH_POINTS)]
    for point in range(0, GRAPH_POINTS - 1, 3):
        c.children.append(mpc_native_curves.cell(
            ui, c.definitions, f'EQ response {point // 3 + 1}', GRAPH_X + point * GRAPH_STEP, GRAPH_Y,
            GRAPH_STEP, GRAPH_H, levels[point:point + 4], c.byid[mpc_graphics.TIME_KEY], 'ffff304a'))

    switch = ui.entry('toggle', 'Button', ui.button_data(FX_SWITCH_ON, FX_SWITCH_OFF, 1, 1),
                      '0 0 100 48', 'No', 'Show', 'Always')
    c.define('EqEnabledSwitch', [switch], [ui.action('Mouse Down', 'Q-Link', 'Data'),
                                          ui.action('Enter Pressed', 'Toggle Switch', 'Data')])

    def add_switch(name, key, x, y, qlink):
        index = c.byid[key]
        c.children.append(ui.entry(name, 'EqEnabledSwitch', ui.obj(('version', 1), ('handleName', 'Data')),
                                  f'{x} {y} 100 48', 'Yes', 'Hide', 'Always',
                                  remap=[('Data', f'Parameter {index}')]))
        c.slots.append(dict(index=index, x=x, y=y, w=100, h=48, style='fxswitch'))
        c.mapping[f'Q-Link {qlink}'] = index

    passive, editors = [], []
    for position, ((band, title, x, width, slots), colour, enable_key, toggle_qlink) in enumerate(
            zip(BANDS, BAND_COLOURS, BAND_ENABLE_KEYS, BAND_TOGGLE_QLINKS)):
        select_x, select_y = BAND_BUTTONS[position]
        selector_bounds = f'{select_x} {select_y} 112 60'
        band_enabled = c.byid[enable_key]
        enable_gate = f'IndexedEnabling/1/2/Parameter {band_enabled}'
        disabled_gate = f'IndexedEnabling/0/2/Parameter {band_enabled}'
        select_gate = f'IndexedEnabling/{position}/{len(BANDS)}/{BAND_SELECTOR}'
        tint = 'ff' + colour[1:]
        caption = f'EqBandCaption{band}'
        c.define(caption, [c.label('Caption', band.upper(), '0 0 112 60', 30, tint,
                                  align='horizontallyCentred verticallyCentred')], [], ignore_mouse=True)
        c.children.append(ui.entry(f'{band} edit caption', caption,
                                  ui.obj(('version', 1), ('handleName', 'Data')),
                                  selector_bounds, 'No', 'Show', 'Always'))
        active_marker = f'EqBandSelected{band}'
        c.define(active_marker, [], [], background=tint, ignore_mouse=True)
        c.children.append(ui.entry(f'{band} selected edit target', active_marker,
                                  ui.obj(('version', 1), ('handleName', 'Data')),
                                  f'{select_x + 12} {select_y + 51} 88 3', 'No', 'Hide', 'Always',
                                  remap=[('Data', BAND_SELECTOR)], invalidating=[select_gate]))
        # The translucent Button owns the entire hit area, including its caption.
        button = ui.button_data(BAND_BUTTON_IMAGE, BAND_BUTTON_IMAGE, position, len(BANDS))
        put(button, 'handleName', BAND_SELECTOR)
        c.children.append(ui.entry(f'Edit {band} band', 'Button', button,
                                  selector_bounds, 'Yes', 'Show', 'Always'))
        add_switch(f'{band} band On', enable_key, select_x + 116, select_y + 6, toggle_qlink)

        freq_key, gain_key = band_keys(band)
        freq = c.params[c.byid[freq_key]]
        gain = c.params[c.byid[gain_key]]
        left, right, top, bottom = band_geometry(band, freq, gain)
        for active, nodes, role in ((False, passive, 'marker'), (True, editors, 'editor')):
            axes = ui.obj(('version', 1), ('xPositionHandle', f'Parameter {c.byid[freq_key]}'),
                          ('yPositionHandle', f'Parameter {c.byid[gain_key]}'), ('image', puck_asset(band)))
            gates = [enable_gate, master_gate]
            if active:
                gates.append(select_gate)
            nodes.append(ui.entry(f'{band} EQ {role}', 'XYPad', axes,
                                  f'{left} {top} {right - left + 1} {bottom - top + 1}',
                                  'No', 'Hide', 'Always', invalidating=gates))

        d.rounded_rectangle((x, BAND_PANEL_Y, x + width, 624), radius=8, fill=PANEL, outline=EDGE)
        d.text((x + width // 2, BAND_PANEL_Y + 20), title, font=c.font(30, True), fill=WHITE, anchor='mm')
        flat = c.label(f'{band} EQ flat response', 'Flat',
                       f'{x + 12} {BAND_CONTROL_Y} {width - 24} {BAND_CONTROL_HEIGHT}',
                       VALUE_SIZE, 'ffaeb0b7', align='horizontallyCentred verticallyCentred')
        when(flat, disabled_gate, ui)
        c.children.append(flat)
        keys = (freq_key, gain_key, 'effects.eqMidQ') if band == 'Mid' else (freq_key, gain_key)
        captions = ('Frequency', 'Gain', 'Q')[:len(keys)]
        cx = x + (width - CONTROL_WIDTH * len(keys)) // 2
        for key, caption, qlink in zip(keys, captions, slots, strict=True):
            index = c.byid[key]
            control = c.control(index, cx, BAND_CONTROL_Y, CONTROL_WIDTH, BAND_CONTROL_HEIGHT, 'eqDetail', caption)
            put(get(control, 'componentData'), 'name', f'{band} EQ {caption.title()}')
            when(control, enable_gate, ui)
            c.children.append(control)
            c.slots.append(dict(index=index, x=cx, y=BAND_CONTROL_Y, w=CONTROL_WIDTH, h=BAND_CONTROL_HEIGHT,
                                style='eqDetail', caption=caption, eq_band_enabled=band_enabled))
            c.mapping[f'Q-Link {qlink}'] = index
            cx += CONTROL_WIDTH
        c.rects.append(f'{x + 2} {BAND_CONTROL_Y - 4} {width - 4} {BAND_CONTROL_HEIGHT + 8}')

    # The bands overlap in frequency. Only the selected pad can catch a drag.
    c.children.extend(passive)
    c.children.append(mpc_native_curves.shield(ui, c.definitions, 'EQ passive marker shield',
                                             f'{GRAPH_X} {GRAPH_Y} {GRAPH_W} {GRAPH_H}'))
    c.children.extend(editors)
    add_switch('EQ On', 'effects.eqEnabled', ENABLE_X, ENABLE_Y, 1)
    c.rects.append(f'{ENABLE_X - 4} {ENABLE_Y - 4} 108 56')
    return True


def render(c):
    d = c.draw
    master_enabled = c.params[c.byid['effects.eqEnabled']]['default']
    response = [.5] * GRAPH_POINTS
    if master_enabled:
        response = [c.params[c.byid[f'visual.eq.{point}']]['default'] for point in range(GRAPH_POINTS)]
    points = [(GRAPH_X + point * GRAPH_STEP, GRAPH_Y + mpc_native_curves.native_y(level, GRAPH_H))
              for point, level in enumerate(response)]
    d.line(points, fill='#ff304a', width=4)
    for position, ((band, _title, panel_x, width, _slots), colour, key) in enumerate(
            zip(BANDS, BAND_COLOURS, BAND_ENABLE_KEYS)):
        x, y = BAND_BUTTONS[position]
        c.paste(c.image, BAND_BUTTON_IMAGE, x, y)
        d.text((x + 56, y + 30), band.upper(), font=c.font(30), fill=colour, anchor='mm')
        if position == 0:
            d.rectangle((x + 12, y + 51, x + 99, y + 53), fill=colour)
        enabled = c.params[c.byid[key]]['default']
        c.paste(c.image, FX_SWITCH_ON if enabled else FX_SWITCH_OFF, x + 116, y + 6)
        if not enabled:
            d.text((panel_x + width / 2, BAND_CONTROL_Y + BAND_CONTROL_HEIGHT / 2), 'Flat',
                   font=c.font(VALUE_SIZE), fill=MUTED, anchor='mm')
    for position in (1, 2, 0):
        band = BANDS[position][0]
        if master_enabled and c.params[c.byid[BAND_ENABLE_KEYS[position]]]['default']:
            freq_key, gain_key = band_keys(band)
            frequency, gain = c.params[c.byid[freq_key]], c.params[c.byid[gain_key]]
            if 'nativeEqualizerAxis' in frequency:
                left, right, top, bottom = band_geometry(band, frequency, gain)
                x = round(left + (right - left) * frequency['default'] / 127)
                y = round(bottom + (top - bottom) * gain['default'] / 127)
            else:
                x = frequency_x(frequency['default'])
                y = round(gain_y(gain['default']))
            c.paste(c.image, puck_asset(band), x - 12, y - 12)
    c.paste(c.image, FX_SWITCH_ON if master_enabled else FX_SWITCH_OFF, ENABLE_X, ENABLE_Y)
