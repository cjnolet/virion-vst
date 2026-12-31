"""Native category assignment and management for Settings."""

from mpc_choice_panels import button_art
from mpc_extra_panels import keyboard_button, keyboard_keys, when


PREFIX = 'ui.presetCategories.'
PANEL = 'PresetCategoryDialog'
ROWS = 7
MODE_STEPS = 7
STRIP_X = (24, 524, 1024)
STRIP_Y = 314
STRIP_SIZE = (480, 44)
MANAGE_SIZE = (232, 44)
ROW_SIZE = (1200, 44)
FOOTER_SIZE = (194, 48)


def _face(size, *, warning=False):
    suffix = '-warning' if warning else ''
    return f'preset-category-{size[0]}-{size[1]}{suffix}.png'


def assets(out):
    for size in (STRIP_SIZE, MANAGE_SIZE, ROW_SIZE, FOOTER_SIZE):
        button_art(size, False).save(out / _face(size))
    button_art(FOOTER_SIZE, True).save(out / _face(FOOTER_SIZE, warning=True))


def _handle(c, name):
    return f'Parameter {c.byid[PREFIX + name]}'


def _mode(c, first, last=None):
    handle = _handle(c, 'mode')
    if last is None:
        return f'IndexedEnabling/{first}/{MODE_STEPS}/{handle}'
    return f'RangedEnabling/{first}/{last}/{MODE_STEPS}/{handle}'


def settings_idle(c):
    # MAIN has its own category picker. Use a direct gate for Settings so
    # its controls only depend on whether the Settings category dialog is open.
    return _mode(c, 0)


def _bounds(x, y, size):
    return f'{x} {y} {size[0]} {size[1]}'


def _value(c, name, handle, bounds, *, size=24, colour='fff4f3ef'):
    ui = c.ui
    return ui.entry(name, 'Label', ui.label_data('Value', colour, size, 'left verticallyCentred'),
                    bounds, 'No', 'Show', 'Always', remap=[('Data', handle)])


def _touch(c, name, command, x, y, size, *, gate=None, warning=False):
    return keyboard_button(c, name, command, _bounds(x, y, size), _handle(c, 'command'),
                           _face(size, warning=warning), gate=gate)


def _button(c, name, caption, command, x, y, size=FOOTER_SIZE, *, gate=None, warning=False):
    label = c.label(f'{name} caption', caption, _bounds(x, y, size), 20,
                    'ffff96a6' if warning else 'fff4f3ef',
                    align='horizontallyCentred verticallyCentred')
    if gate:
        when(label, gate, c.ui)
    return [label, _touch(c, name, command, x, y, size, gate=gate, warning=warning)]


def _component(c, name, kind, bounds, *, gate=None):
    ui = c.ui
    return ui.entry(name, kind, ui.obj(('version', 1), ('handleName', 'Data')),
                    bounds, 'Children', 'Show', 'Always',
                    invalidating=[gate] if gate else None)


def _define_dialog(c):
    ui = c.ui
    rows = []
    for row in range(ROWS):
        handle = _handle(c, f'row{row}')
        gate = f'NonZero/{handle}'
        y = 92 + 50 * row
        label = _value(c, f'Preset category option {row + 1} name', handle, f'34 {y} 1164 44')
        when(label, gate, ui)
        rows.extend([label, _touch(c, f'Choose preset category option {row + 1}',
                                   16 + row, 16, y, ROW_SIZE, gate=gate)])
    rows.extend(_button(c, 'Previous category page', 'PREVIOUS', 4, 16, 468))
    rows.extend(_button(c, 'Next category page', 'NEXT', 5, 222, 468))
    c.define('PresetCategoryRows', rows, [])

    c.define('PresetCategoryNameKeyboard', keyboard_keys(
        c, _handle(c, 'command'), 'PresetCategoryKeyCaptions', 'Category name',
        'Local/2/presetCategoryNameSymbols', save_code=13), [])
    c.define('PresetCategoryNameEntry', [
        _value(c, 'New category draft', _handle(c, 'draft'), '16 67 1200 48', size=28),
        _component(c, 'Category name keyboard', 'PresetCategoryNameKeyboard', '0 122 1232 390'),
    ], [])

    dialog = [
        _component(c, 'Manage or assign categories', 'PresetCategoryRows', '0 0 1232 540', gate=_mode(c, 1, 3)),
        _component(c, 'Enter category name', 'PresetCategoryNameEntry', '0 0 1232 540', gate=_mode(c, 4)),
    ]
    for mode, title, subtitle in (
            (1, 'CATEGORY 1', 'Choose a category for this preset.'),
            (2, 'CATEGORY 2', 'Choose a category for this preset.'),
            (3, 'MANAGE CATEGORIES', 'Tap a category to check whether it can be deleted.'),
            (4, 'NEW CATEGORY', None),
            (5, 'DELETE CATEGORY?', None)):
        caption = c.label(f'Category dialog title {mode}', title, '16 10 928 56', 28, 'fff4f3ef')
        when(caption, _mode(c, mode), ui)
        dialog.append(caption)
        if subtitle:
            hint = c.label(f'Category dialog help {mode}', subtitle, '16 63 1200 28', 19, 'ffb8bac0')
            when(hint, _mode(c, mode), ui)
            dialog.append(hint)

    dialog.extend(_button(c, 'Close preset category list', 'DONE', 27, 1022, 14, gate=_mode(c, 1, 3)))
    dialog.extend(_button(c, 'Cancel new preset category', 'CANCEL', 27, 1022, 14, gate=_mode(c, 4)))
    dialog.extend(_button(c, 'Add preset category', 'ADD CATEGORY', 6, 1022, 468, gate=_mode(c, 3)))
    dialog.extend(_button(c, 'Cancel category deletion', 'CANCEL', 27, 804, 468, gate=_mode(c, 5)))
    status = _handle(c, 'status')
    for node in _button(c, 'Confirm category deletion', 'DELETE', 24, 1022, 468,
                        gate=_mode(c, 5), warning=True):
        when(node, f'NonZero/{status}', ui)
        dialog.append(node)
    for first, last, bounds in ((1, 3, '436 464 568 52'), (4, 4, '16 516 1200 23'),
                                 (5, 5, '16 115 1200 60')):
        message = _value(c, f'Preset category message {first}', status, bounds,
                         size=30 if first == 5 else 20, colour='ffff96a6' if first != 5 else 'fff4f3ef')
        when(message, _mode(c, first, last if first != last else None), ui)
        dialog.append(message)
    c.define(PANEL, dialog, [], background='ff141517')


def build(c,*,destination_closed):
    """Append the category controls to the first Settings page."""
    strip = []
    for slot, x in enumerate(STRIP_X[:2]):
        number = slot + 1
        strip.append(c.label(f'Preset category {number} caption', f'CATEGORY {number}',
                             f'{x+12} {STRIP_Y+1} 456 19', 18, 'ffb8bac0'))
        strip.append(_value(c, f'Preset category {number}', _handle(c, f'slot{slot}'),
                            f'{x+12} {STRIP_Y+19} 456 25', size=24))
        strip.append(_touch(c, f'Change preset category {number}', number, x, STRIP_Y, STRIP_SIZE))
    strip.extend(_button(c, 'Manage preset categories', 'MANAGE CATEGORIES', 3, STRIP_X[2], STRIP_Y, MANAGE_SIZE))
    soft_name = f'Parameter {c.byid["ui.softKnob.nameDraft"]}'
    for node in strip:
        when(node, settings_idle(c), c.ui)
        when(node, f'IndexedEnabling/0/2/{soft_name}', c.ui)
        when(node, destination_closed, c.ui)
    c.children.extend(strip)

    _define_dialog(c)
    c.children.append(_component(c, 'Settings preset category dialog', PANEL, '24 88 1232 540', gate=_mode(c, 1, 5)))


def render(c):
    for slot, x in enumerate(STRIP_X[:2]):
        c.paste(c.image, _face(STRIP_SIZE), x, STRIP_Y)
        c.draw.text((x+12, STRIP_Y+10), f'CATEGORY {slot+1}', font=c.font_exact(19),
                    fill='#b8bac0', anchor='lm')
        c.draw.text((x+12, STRIP_Y+32), 'Uncategorized', font=c.font_exact(24),
                    fill='#f4f3ef', anchor='lm')
    c.paste(c.image, _face(MANAGE_SIZE), STRIP_X[2], STRIP_Y)
    c.draw.text((STRIP_X[2]+MANAGE_SIZE[0]//2, STRIP_Y+MANAGE_SIZE[1]//2), 'MANAGE CATEGORIES',
                font=c.font_exact(21), fill='#f4f3ef', anchor='mm')
