"""One searchable list for TI matrix sources and destinations."""

import re
from types import SimpleNamespace

from mpc_extra_panels import (
    KEYBOARD_FOOTER_BOUNDS, PRESET_LIST_ROWS, PRESET_ROW_HEIGHT, PRESET_ROW_WIDTH,
    PRESET_SCROLL_HEIGHT, PRESET_SCROLL_WIDTH, PRESET_SCROLL_X, PRESET_SEARCH_FACE,
    PRESET_SEARCH_TEXT_X, PRESET_SELECTION_BACKGROUND, keyboard_button, keyboard_keys, when,
)
from mpc_navigation import get, put
from mpc_soft_destination_picker import SEARCH_HIT_FACE


LIST_TOP = 136


def install(ui, definitions, tab, physical, parameters):
    def define(key, children, actions=(), background='00000000', **kwargs):
        definition=ui.component_definition(list(actions),children,background,**kwargs)
        definitions.append(ui.obj(('key',key),('value',definition)))

    def handle(name):
        return f'Parameter {physical[name]}'

    def shared(name):
        return handle(f'ui.choice.shared.{name}')

    def label(name,text,bounds,size,colour='fff4f3ef',kind='Text',*,align='left verticallyCentred',target=None):
        return ui.entry(name,'Label',ui.label_data(kind,colour,size,align,text=text),
                        bounds,'No','Show','Always',remap=[('Data',target)] if target else ())

    mode=shared('open')
    cursor=shared('cursor')
    confirm=shared('confirm')
    command=handle('ui.softDestinationPicker.command')
    list_gate=f'IndexedEnabling/2/4/{mode}'
    keyboard_gate=f'IndexedEnabling/3/4/{mode}'
    confirm_action=ui.action('Enter Pressed','Toggle Switch',confirm)

    def component(name,key,bounds,*,focus='Children',target=None,gate=None):
        return ui.entry(name,key,ui.obj(('version',1),('handleName','Data')),bounds,focus,
                        'Hide' if gate else 'Show','Always',remap=[('Data',target)] if target else (),
                        invalidating=[gate] if gate else None)

    def button(name,text,code,bounds,face):
        return [label(name+' caption',text,bounds,26,align='horizontallyCentred verticallyCentred'),
                keyboard_button(context,name,code,bounds,command,face)]

    root=get(tab,'componentDefinition')
    # The field displays the actual assignment, while the hardware wheel
    # owns only the searchable list's cursor.
    selectors={f'MatrixSelector{index}' for index,p in enumerate(parameters)
               if re.fullmatch(r'ui\.tiMatrix\.[0-5]\.(?:source|dest[0-2])',p['id'])}
    for definition in definitions:
        if get(definition,'key') in selectors:
            readout,=(node for node in get(get(definition,'value'),'componentsData')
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
        label('Matrix search query',None,f'{PRESET_SEARCH_TEXT_X} 0 1064 48',30,kind='Value',target=search_text),
        label('Matrix keyboard hint','ABC','1148 0 64 48',20,'ffb8bac0',align='right verticallyCentred'),
        keyboard_button(context,'Search matrix choices',4,'0 0 1232 48',command,SEARCH_HIT_FACE,gate=list_gate),
    ],bg_image=PRESET_SEARCH_FACE)

    define('MatrixChoiceHighlight',[],background='ff'+PRESET_SELECTION_BACKGROUND[1:],ignore_mouse=True)
    rows=[]
    for row in range(PRESET_LIST_ROWS):
        name=f'MatrixChoiceRow{row}'
        y=LIST_TOP+row*PRESET_ROW_HEIGHT
        row_target=shared(f'row{row}')
        define(name,[
            component('Matrix choice highlight','MatrixChoiceHighlight',f'0 0 {PRESET_ROW_WIDTH} {PRESET_ROW_HEIGHT}',
                      focus='No',gate=f'IndexedEnabling/{row+1}/14/{shared("page")}'),
            label('Matrix choice name',None,f'16 0 {PRESET_ROW_WIDTH-32} {PRESET_ROW_HEIGHT}',
                  28,kind='Value',target=row_target),
            ui.entry('Matrix choice divider','Separator',
                     ui.obj(('version',1),('colour','ff303236'),('separatorType',1)),
                     f'16 {PRESET_ROW_HEIGHT-2} {PRESET_ROW_WIDTH-32} 1','No','Show','Always'),
        ],[
            ui.action('Mouse Down','Toggle Switch',handle(f'browser.select.{row}')),
            ui.action('Double Click','Toggle Switch',handle(f'browser.load.{row}')),
            confirm_action,
        ])
        item=component(f'Matrix choice row {row+1}',name,
                       f'0 {y} {PRESET_ROW_WIDTH} {PRESET_ROW_HEIGHT}',
                       focus='Yes',target=cursor,gate=list_gate)
        when(item,f'NonZero/{row_target}',ui)
        rows.append(item)
    rows.append(ui.entry('Matrix choice scrollbar','Slider',
                         ui.obj(('version',3),('sliderType','TrackAndThumb'),('direction','Vertical'),
                                ('thumbImage','preset-scroll-thumb.png'),('thumbTrackVisible',True),
                                ('revealedImage',''),('handleName',handle('ui.softDestinationPicker.scroll'))),
                         f'{PRESET_SCROLL_X} {LIST_TOP} {PRESET_SCROLL_WIDTH} {PRESET_SCROLL_HEIGHT}',
                         'No','Hide','Always',invalidating=[list_gate,f'RangedEnabling/8/10/11/{shared("count")}']))
    empty=label('No matrix choice matches','No matches',f'0 {LIST_TOP+41} 1232 70',28,
                'ffb8bac0',align='horizontallyCentred verticallyCentred')
    when(empty,list_gate,ui)
    when(empty,f'IndexedEnabling/0/11/{shared("count")}',ui)
    rows.append(empty)

    keyboard=keyboard_keys(context,command,'MatrixChoiceKeyCaptions','Matrix search',
                           'Local/2/matrixChoiceSymbols')
    keyboard.extend(button('Done searching matrix choices','DONE',13,KEYBOARD_FOOTER_BOUNDS['Done'],
                           'preset-key-246-60.png'))
    define('MatrixChoiceKeyboard',keyboard)
    select_size=(176,44)
    define('MatrixChoiceSelect',[
        label('Select matrix choice caption','Select',f'0 0 {select_size[0]} {select_size[1]}',
              26,align='horizontallyCentred verticallyCentred'),
    ],[ui.action('Mouse Down','Toggle Switch',confirm),confirm_action],background='ff303239')
    select=component('Select matrix choice','MatrixChoiceSelect',f'1056 470 {select_size[0]} {select_size[1]}',
                     focus='Yes',target=cursor,gate=list_gate)
    when(select,f'NonZero/{shared("count")}',ui)
    define('MatrixChoicePicker',[
        label('Matrix choice title',None,'16 10 940 56',32,kind='Value',target=shared('title')),
        *button('Close matrix picker','CLOSE',5,'1026 10 194 60','preset-key-194-60.png'),
        component('Matrix search field','MatrixChoiceSearchField','0 74 1232 48'),
        # Mount the rows directly, as in MAIN's preset list. Each focusable
        # row resolves its own cursor instead of inheriting a panel binding.
        *rows,
        component('Matrix keyboard','MatrixChoiceKeyboard','0 126 1232 390',
                  target=keyboard_gate,gate=keyboard_gate),
        select,
    ],[confirm_action],background='ff141517')
    get(root,'componentsData').append(component('Searchable matrix picker','MatrixChoicePicker',
                                              '24 88 1232 540',focus='Yes',target=cursor,
                                              gate=f'RangedEnabling/2/3/4/{mode}'))
