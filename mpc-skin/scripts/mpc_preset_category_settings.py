"""Native category assignment and management for Settings."""

from mpc_choice_panels import button_art
from mpc_extra_panels import (
    PRESET_LIST_ROWS, PRESET_ROW_HEIGHT, PRESET_ROW_TOUCH_FACE, PRESET_ROW_WIDTH,
    PRESET_SCROLL_HEIGHT, PRESET_SCROLL_WIDTH, PRESET_SCROLL_X, PRESET_SELECTION_BACKGROUND,
    keyboard_button, keyboard_keys, when,
)
import mpc_settings_view


PREFIX = 'ui.presetCategories.'
PANEL = 'PresetCategoryDialog'
STRIP_X = (24, 524, 1024)
STRIP_Y = 314
STRIP_SIZE = (480, 44)
MANAGE_SIZE = (232, 44)
FOOTER_SIZE = (194, 48)
LIST_Y = 92


def _face(size, *, warning=False):
    suffix = '-warning' if warning else ''
    return f'preset-category-{size[0]}-{size[1]}{suffix}.png'


def assets(out):
    for size in (STRIP_SIZE, MANAGE_SIZE, FOOTER_SIZE):
        button_art(size, False).save(out / _face(size))
    button_art(FOOTER_SIZE, True).save(out / _face(FOOTER_SIZE, warning=True))


def _handle(c, name):
    return f'Parameter {c.byid[PREFIX + name]}'


def _mode(c, first, last=None):
    offset = mpc_settings_view.CATEGORY_OFFSET
    return mpc_settings_view.gate(c, offset + first, None if last is None else offset + last)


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


def _panel(c, name, kind, bounds, first, last=None):
    offset = mpc_settings_view.CATEGORY_OFFSET
    return mpc_settings_view.panel(c, name, kind, bounds, offset + first,
                                   None if last is None else offset + last)


def _define_dialog(c):
    ui = c.ui
    cursor = _handle(c, 'cursor')
    selection = _handle(c, 'selectionRow')
    confirm = _handle(c, 'confirm')
    count = _handle(c, 'count')
    count_steps = int(c.params[c.byid[PREFIX + 'count']]['max']) + 1
    highlight = 'PresetSettingsCategoryHighlight'
    data = ui.obj(('version', 1), ('handleName', 'Data'))
    c.define(highlight, [], [], background='ff' + PRESET_SELECTION_BACKGROUND[1:], ignore_mouse=True)
    rows = []
    for row in range(PRESET_LIST_ROWS):
        handle = _handle(c, f'row{row}')
        name = f'Preset category option {row + 1}'
        kind = f'PresetSettingsCategoryRow{row}'
        row_bounds = f'0 0 {PRESET_ROW_WIDTH} {PRESET_ROW_HEIGHT}'
        c.define(kind, [
            ui.entry(f'{name} highlight', highlight, data, row_bounds, 'No', 'Show', 'Always',
                     invalidating=[f'IndexedEnabling/{row + 1}/{PRESET_LIST_ROWS + 1}/{selection}']),
            _value(c, f'{name} name', handle, f'16 0 {PRESET_ROW_WIDTH - 32} {PRESET_ROW_HEIGHT}'),
            ui.entry(f'{name} divider', 'Separator',
                     ui.obj(('version', 1), ('colour', 'ff303236'), ('separatorType', 1)),
                     f'16 {PRESET_ROW_HEIGHT - 2} {PRESET_ROW_WIDTH - 32} 1', 'No', 'Show', 'Always'),
            keyboard_button(c, f'Choose preset category option {row + 1}', 16 + row, row_bounds,
                            _handle(c, 'command'), PRESET_ROW_TOUCH_FACE),
        ], [ui.action('Enter Pressed', 'Toggle Switch', confirm)])
        rows.append(ui.entry(name, kind, data,
                             f'0 {LIST_Y + row * PRESET_ROW_HEIGHT} {PRESET_ROW_WIDTH} {PRESET_ROW_HEIGHT}',
                             'Yes', 'Hide', 'Always', remap=[('Data', cursor)],
                             invalidating=[f'NonZero/{handle}']))
    slider = ui.obj(('version', 3), ('sliderType', 'TrackAndThumb'), ('direction', 'Vertical'),
                    ('thumbImage', 'preset-scroll-thumb.png'), ('thumbTrackVisible', True),
                    ('revealedImage', ''), ('handleName', _handle(c, 'scroll')))
    rows.append(ui.entry('Settings category scrollbar', 'Slider', slider,
                         f'{PRESET_SCROLL_X} {LIST_Y} {PRESET_SCROLL_WIDTH} {PRESET_SCROLL_HEIGHT}',
                         'No', 'Hide', 'Always',
                         invalidating=[f'RangedEnabling/{PRESET_LIST_ROWS + 1}/{count_steps - 1}/{count_steps}/{count}']))
    rows.append(c.label('Settings category navigation', 'SCROLLBAR OR WHEEL  ·  DOUBLE-TAP OR PRESS TO SELECT',
                        '16 424 900 32', 15, 'ffb8bac0'))
    select = 'PresetCategorySelectionConfirm'
    c.define(select, [c.label('Select caption', 'SELECT', _bounds(0, 0, FOOTER_SIZE), 22, 'fff4f3ef',
                              align='horizontallyCentred verticallyCentred')],
             [ui.action(event, 'Toggle Switch', confirm) for event in ('Mouse Down', 'Enter Pressed')],
             background='ff303239')
    rows.append(ui.entry('Select preset category', select, data, _bounds(1022, 468, FOOTER_SIZE),
                         'Yes', 'Hide', 'Always', remap=[('Data', cursor)],
                         invalidating=[f'NonZero/{selection}']))
    c.define('PresetCategoryRows', rows, [])

    c.define('PresetCategoryNameKeyboard', keyboard_keys(
        c, _handle(c, 'command'), 'PresetCategoryKeyCaptions', 'Category name',
        'Local/2/presetCategoryNameSymbols', save_code=13), [])
    c.define('PresetCategoryNameField', [
        c.label('Category name caption', 'NAME', '16 0 88 48', 19, 'ffb8bac0'),
        _value(c, 'New category draft', _handle(c, 'draft'), '112 0 1072 48', size=28),
    ], [], background='ff212225', ignore_mouse=True)
    c.define('PresetCategoryNameEntry', [
        ui.entry('Category name field', 'PresetCategoryNameField', data, '16 67 1200 48', 'No', 'Show', 'Always'),
        _panel(c, 'Category name keyboard', 'PresetCategoryNameKeyboard', '0 122 1232 390', 4),
    ], [])

    dialog = [
        _panel(c, 'Manage or assign categories', 'PresetCategoryRows', '0 0 1232 540', 1, 3),
        _panel(c, 'Enter category name', 'PresetCategoryNameEntry', '0 0 1232 540', 4),
    ]
    for mode, title, subtitle in (
            (1, 'CATEGORY 1', 'Choose a category for this preset.'),
            (2, 'CATEGORY 2', 'Choose a category for this preset.'),
            (3, 'MANAGE CATEGORIES', 'Select a category to check whether it can be deleted.'),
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
    dialog.extend(_button(c, 'Add preset category', 'ADD CATEGORY', 6, 16, 468, gate=_mode(c, 1, 3)))
    dialog.extend(_button(c, 'Cancel category deletion', 'CANCEL', 27, 804, 468, gate=_mode(c, 5)))
    status = _handle(c, 'status')
    for node in _button(c, 'Confirm category deletion', 'DELETE', 24, 1022, 468,
                        gate=_mode(c, 5), warning=True):
        when(node, f'NonZero/{status}', ui)
        dialog.append(node)
    for first, last, bounds in ((1, 3, '228 464 776 52'), (4, 4, '16 516 1200 23'),
                                 (5, 5, '16 115 1200 60')):
        message = _value(c, f'Preset category message {first}', status, bounds,
                         size=30 if first == 5 else 20, colour='ffff96a6' if first != 5 else 'fff4f3ef')
        when(message, _mode(c, first, last if first != last else None), ui)
        dialog.append(message)
    c.define(PANEL, dialog, [], background='ff141517')


def build(c):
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
    c.children.extend(strip)

    _define_dialog(c)
    return _panel(c, 'Settings preset category dialog', PANEL, '24 88 1232 540', 1, 5)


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
