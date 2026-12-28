"""Per-preset pitch-wheel controls for the primary Settings page."""

RANGES = ('tiModulation.bendUp', 'tiModulation.bendDown')
SCALE = 'tiModulation.benderScale'
PARAMETERS = (*RANGES, SCALE)


def build(c):
    ui = c.ui
    for identity, title, x, link in zip(RANGES, ('BEND UP', 'BEND DOWN'), (512, 752), (5, 6)):
        index = c.byid[identity]
        c.children.append(c.control(index, x, 124, 224, 124, 'mixerMain', title))
        c.slots.append(dict(index=index, x=x, y=124, w=224, h=124, style='mixerMain', caption=title))
        c.mapping[f'Q-Link {link}'] = index

    title = 'BENDER SCALE'
    x, y, width, height = 992, 149, 224, 72
    index = c.byid[SCALE]
    align = 'horizontallyCentred verticallyCentred'
    c.define('BenderScaleControl', [
        c.label('caption', title, '0 2 224 24', 15, 'fff4f3ef', align=align),
        c.label('scale', None, '0 26 224 44', 19, 'fff4f3ef', 'Value', align=align),
        ui.entry('focus', 'Focus', ui.focus_data('ffed2443'), '0 0 224 72', 'No', 'Show', 'WhenFocussed'),
    ], [
        ui.action('Mouse Down', 'Q-Link', 'Data'),
        ui.action('Mouse Down', 'Toggle Switch', 'Data'),
        ui.action('Enter Pressed', 'Toggle Switch', 'Data'),
    ], background='ff18191d')
    c.children.append(ui.entry('Bender Scale', 'BenderScaleControl',
        ui.obj(('version', 1), ('handleName', 'Data')),
        f'{x} {y} {width} {height}', 'Yes', 'Hide', 'Always', remap=[('Data', f'Parameter {index}')]))
    c.slots.append(dict(index=index, x=x, y=y, w=width, h=height, style='benderScale', caption=title))
    c.mapping['Q-Link 7'] = index
