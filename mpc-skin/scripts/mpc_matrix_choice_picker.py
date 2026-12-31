"""One searchable list for TI matrix sources and destinations."""

import re
from types import SimpleNamespace

import mpc_picker_primitives as picker
from mpc_extra_panels import (
    PRESET_LIST_ROWS, PRESET_ROW_HEIGHT, PRESET_ROW_WIDTH,
    PRESET_SCROLL_HEIGHT, PRESET_SCROLL_WIDTH, PRESET_SCROLL_X, PRESET_SEARCH_FACE,
    PRESET_SEARCH_TEXT_X, PRESET_SELECTION_BACKGROUND,
)
from mpc_navigation import get, put


LIST_TOP = 136


def install(ui, definitions, tab, physical, parameters):
    def define(key, children, actions=(), background='00000000', *, fine_wheel=False, **kwargs):
        definition=ui.component_definition(list(actions),children,background,**kwargs)
        if fine_wheel:picker.use_fine_wheel(definition)
        definitions.append(ui.obj(('key',key),('value',definition)))

    def handle(name):
        return f'Parameter {physical[name]}'

    def shared(name):
        return handle(f'ui.choice.shared.{name}')

    def label(name,text,bounds,size,colour='fff4f3ef',*,align='left verticallyCentred'):
        return ui.entry(name,'Label',ui.label_data('Text',colour,size,align,text=text),
                        bounds,'No','Show','Always')

    mode=shared('open')
    cursor=shared('cursor')
    confirm=shared('confirm')
    command=handle('ui.softDestinationPicker.command')
    list_gate=f'IndexedEnabling/2/4/{mode}'
    keyboard_gate=f'IndexedEnabling/3/4/{mode}'
    root=get(tab,'componentDefinition')
    # The field displays the actual assignment, while the hardware wheel
    # owns only the searchable list's cursor.
    selectors={f'MatrixSelector{index}' for index,p in enumerate(parameters)
               if re.fullmatch(r'ui\.tiMatrix\.[0-5]\.(?:source|dest[0-2])',p['id'])}
    for definition in definitions:
        if get(definition,'key') in selectors:
            selector=get(definition,'value')
            picker.use_fine_wheel(selector)
            readout,=(node for node in get(selector,'componentsData')
                      if get(get(node,'componentData'),'name')=='Selected option')
            put(get(get(readout,'componentData'),'data'),'handleName','MatrixChoiceValue')
    for node in get(root,'componentsData'):
        if get(get(node,'componentData'),'type') in selectors:
            mappings=get(get(node,'handle remapping'),'map')
            data,=(pair for pair in mappings if get(pair,'key')=='Data')
            mappings.append(ui.obj(('key','MatrixChoiceValue'),('value',get(data,'value'))))
            put(data,'value',cursor)

    context=SimpleNamespace(ui=ui,define=define,label=label)
    search_text=handle('ui.softDestinationPicker.searchText')
    define('MatrixChoiceSearchField',[
        picker.value_label(ui,'Matrix search query',search_text,f'{PRESET_SEARCH_TEXT_X} 0 1064 48',30),
        label('Matrix keyboard hint','ABC','1148 0 64 48',20,'ffb8bac0',align='right verticallyCentred'),
        picker.command_button(ui,'Search matrix choices',4,'0 0 1232 48',command,picker.SEARCH_HIT_FACE,
                              gates=[list_gate]),
    ],bg_image=PRESET_SEARCH_FACE)

    define('MatrixChoiceHighlight',[],background='ff'+PRESET_SELECTION_BACKGROUND[1:],ignore_mouse=True)
    rows=[]
    for row in range(PRESET_LIST_ROWS):
        name=f'MatrixChoiceRow{row}'
        y=LIST_TOP+row*PRESET_ROW_HEIGHT
        row_target=shared(f'row{row}')
        define(name,[
            picker.component(ui,'Matrix choice highlight','MatrixChoiceHighlight',
                             f'0 0 {PRESET_ROW_WIDTH} {PRESET_ROW_HEIGHT}',invalid='Hide',
                             gates=[f'IndexedEnabling/{row+1}/14/{shared("page")}']),
            picker.value_label(ui,'Matrix choice name',row_target,
                               f'16 0 {PRESET_ROW_WIDTH-32} {PRESET_ROW_HEIGHT}',28),
            picker.divider(ui,'Matrix choice divider',f'16 {PRESET_ROW_HEIGHT-2} {PRESET_ROW_WIDTH-32} 1'),
        ],[
            ui.action('Mouse Down','Toggle Switch',handle(f'browser.select.{row}')),
            ui.action('Double Click','Toggle Switch',handle(f'browser.load.{row}')),
            *picker.toggle_actions(ui,confirm,('Enter Pressed',)),
        ],fine_wheel=True)
        rows.append(picker.list_row(ui,f'Matrix choice row {row+1}',name,
                                    f'0 {y} {PRESET_ROW_WIDTH} {PRESET_ROW_HEIGHT}',cursor,
                                    gates=[list_gate,f'NonZero/{row_target}']))
    rows.append(picker.scrollbar(ui,'Matrix choice scrollbar',handle('ui.softDestinationPicker.scroll'),
                                 f'{PRESET_SCROLL_X} {LIST_TOP} {PRESET_SCROLL_WIDTH} {PRESET_SCROLL_HEIGHT}',
                                 gates=[list_gate,f'RangedEnabling/8/10/11/{shared("count")}']))
    empty=label('No matrix choice matches','No matches',f'0 {LIST_TOP+41} 1232 70',28,
                'ffb8bac0',align='horizontallyCentred verticallyCentred')
    picker.when(empty,list_gate,ui)
    picker.when(empty,f'IndexedEnabling/0/11/{shared("count")}',ui)
    rows.append(empty)

    keyboard=picker.keyboard_keys(context,command,'MatrixChoiceKeyCaptions','Matrix search',
                                  'Local/2/matrixChoiceSymbols')
    keyboard.extend(picker.labeled_command(context,'Done searching matrix choices','DONE',13,
                                           picker.KEYBOARD_FOOTER_BOUNDS['Done'],command,
                                           'preset-key-246-60.png',size=26))
    define('MatrixChoiceKeyboard',keyboard)
    select_size=(176,44)
    define('MatrixChoiceSelect',[
        label('Select matrix choice caption','Select',f'0 0 {select_size[0]} {select_size[1]}',
              26,align='horizontallyCentred verticallyCentred'),
    ],picker.toggle_actions(ui,confirm),background='ff303239',fine_wheel=True)
    select=picker.component(ui,'Select matrix choice','MatrixChoiceSelect',
                            f'1056 470 {select_size[0]} {select_size[1]}',
                            focus='Yes',invalid='Hide',target=cursor,
                            gates=[list_gate,f'NonZero/{shared("count")}'])
    define('MatrixChoicePicker',[
        picker.value_label(ui,'Matrix choice title',shared('title'),'16 10 940 56',32),
        *picker.labeled_command(context,'Close matrix picker','CLOSE',5,'1026 10 194 60',command,
                                'preset-key-194-60.png',size=26),
        picker.component(ui,'Matrix search field','MatrixChoiceSearchField','0 74 1232 48',focus='Children'),
        # Mount the rows directly, as in MAIN's preset list. Each focusable
        # row resolves its own cursor instead of inheriting a panel binding.
        *rows,
        picker.component(ui,'Matrix keyboard','MatrixChoiceKeyboard','0 126 1232 390',
                         focus='Children',invalid='Hide',target=keyboard_gate,gates=[keyboard_gate]),
        select,
    ],background='ff141517')
    get(root,'componentsData').append(picker.component(ui,'Searchable matrix picker','MatrixChoicePicker',
                                                       '24 88 1232 540',focus='Children',invalid='Hide',
                                                       target=cursor,gates=[f'RangedEnabling/2/3/4/{mode}']))
