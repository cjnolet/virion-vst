"""Settings destination picker using the preset browser's list and keyboard."""

from PIL import Image
import mpc_picker_primitives as picker
import mpc_settings_view

from mpc_extra_panels import (
    PRESET_LIST_ROWS, PRESET_ROW_HEIGHT, PRESET_ROW_WIDTH,
    PRESET_SCROLL_HEIGHT, PRESET_SCROLL_WIDTH, PRESET_SCROLL_X, PRESET_SEARCH_FACE,
    PRESET_SEARCH_TEXT_X, PRESET_SELECT_CAPTION, PRESET_SELECTION_BACKGROUND,
)


FIELD_FACE='soft-destination-field.png'
LIST_Y=136


def _handle(c,field):
    return f'Parameter {c.byid["ui.softDestinationPicker."+field]}'


def assets(out):
    # The Settings fields and the search bar use transparent touch targets.
    for name,size in ((FIELD_FACE,(368,48)),(picker.SEARCH_HIT_FACE,(1232,48))):
        Image.new('RGBA',size,(0,0,0,1)).save(out/name)


def opener(c,slot,left,destination):
    name=f'Soft Knob {slot+1} destination'
    return [
        picker.value_label(c.ui,name,f'Parameter {destination}',f'{left+28} 558 320 48',25),
        c.label(f'{name} arrow','v',f'{left+352} 558 24 48',17,'ffaeb0b7',
                align='horizontallyCentred verticallyCentred'),
        picker.command_button(c.ui,f'Choose {name}',slot+1,f'{left+16} 558 368 48',
                              _handle(c,'command'),FIELD_FACE,focus='Yes'),
    ]


def build(c):
    ui=c.ui
    command=_handle(c,'command')
    cursor=_handle(c,'cursor')
    confirm=_handle(c,'confirm')
    count=_handle(c,'count')
    count_steps=int(c.params[c.byid['ui.softDestinationPicker.count']]['max'])+1
    list_gate=mpc_settings_view.gate(c,2)
    search_children=[
        picker.value_label(ui,'Destination search text',_handle(c,'searchText'),
                           f'{PRESET_SEARCH_TEXT_X} 0 1064 48',26),
        c.label('Destination keyboard hint','ABC','1148 0 64 48',16,'ffb8bac0',
                align='right verticallyCentred'),
        picker.command_button(ui,'Search destinations',4,'0 0 1232 48',command,picker.SEARCH_HIT_FACE,
                              gates=[list_gate]),
    ]
    c.define('SoftDestinationSearchField',search_children,[],background_image=PRESET_SEARCH_FACE)

    c.define('SoftDestinationHighlight',[],[],background='ff'+PRESET_SELECTION_BACKGROUND[1:],ignore_mouse=True)
    rows=[]
    for row in range(PRESET_LIST_ROWS):
        row_handle=_handle(c,f'row{row}')
        name=f'Destination row {row+1}'
        key=f'SoftDestinationRow{row}'
        bounds=f'0 0 {PRESET_ROW_WIDTH} {PRESET_ROW_HEIGHT}'
        c.define(key,[
            picker.component(ui,name+' current','SoftDestinationHighlight',bounds,
                             gates=[f'RangedEnabling/129/256/257/{row_handle}']),
            picker.value_label(ui,name+' label',row_handle,f'16 0 {PRESET_ROW_WIDTH-32} {PRESET_ROW_HEIGHT}',24),
            picker.divider(ui,name+' divider',f'16 {PRESET_ROW_HEIGHT-2} {PRESET_ROW_WIDTH-32} 1'),
        ],[
            ui.action('Mouse Down','Toggle Switch',f"Parameter {c.byid[f'browser.select.{row}']}"),
            ui.action('Double Click','Toggle Switch',f"Parameter {c.byid[f'browser.load.{row}']}"),
            *picker.toggle_actions(ui,confirm,('Enter Pressed',)),
        ],fine_wheel=True)
        rows.append(picker.list_row(ui,name,key,
                                    f'0 {row*PRESET_ROW_HEIGHT} {PRESET_ROW_WIDTH} {PRESET_ROW_HEIGHT}',cursor,
                                    gates=[list_gate,f'NonZero/{row_handle}']))
    rows.append(picker.scrollbar(ui,'Destination scrollbar',_handle(c,'scroll'),
                                 f'{PRESET_SCROLL_X} 0 {PRESET_SCROLL_WIDTH} {PRESET_SCROLL_HEIGHT}',
                                 gates=[list_gate,f'RangedEnabling/{PRESET_LIST_ROWS+1}/{count_steps-1}/{count_steps}/{count}']))
    empty=c.label('No destination matches','No matching destinations','0 41 1232 70',23,'ffb8bac0',
                  align='horizontallyCentred verticallyCentred')
    picker.when(empty,f'IndexedEnabling/0/{count_steps}/{count}',ui)
    rows.append(empty)
    select='SoftDestinationSelect'
    c.define(select,[
        c.label('Select destination caption',PRESET_SELECT_CAPTION,'0 0 176 44',22,'fff4f3ef',
                align='horizontallyCentred verticallyCentred'),
    ],picker.toggle_actions(ui,confirm),background='ff303239',fine_wheel=True)
    rows.append(picker.component(ui,'Select destination',select,'1056 334 176 44',
                                 focus='Yes',invalid='Hide',target=cursor,
                                 gates=[list_gate,f'NonZero/{count}']))
    c.define('SoftDestinationRows',rows,[])

    keys=picker.keyboard_keys(c,command,'SoftDestinationKeyCaptions','Destination search',
                              'Local/2/softDestinationSymbols')
    keys.extend(picker.labeled_command(c,'Done searching destinations','DONE',13,
                                       picker.KEYBOARD_FOOTER_BOUNDS['Done'],command,'preset-key-246-60.png'))
    c.define('SoftDestinationKeyboard',keys,[])

    close=picker.list_close(c,'Close destination picker','SoftDestinationClose',command,
                            command=5,button_name='Activate destination close',invalid='Hide')
    c.define('SoftDestinationPicker',[
        c.label('Destination picker title','SOFT KNOB DESTINATION','16 10 940 56',28,'fff4f3ef'),
        close,
        picker.component(ui,'Destination search field','SoftDestinationSearchField','0 74 1232 48',focus='Children'),
        mpc_settings_view.panel(c,'Destination results','SoftDestinationRows',f'0 {LIST_Y} 1232 378',2),
        mpc_settings_view.panel(c,'Destination keyboard','SoftDestinationKeyboard','0 126 1232 390',3),
    ],[],background='ff141517')
    c.children.append(mpc_settings_view.panel(c,'Soft Knob destination picker','SoftDestinationPicker',
                                              '24 88 1232 540',2,3))
