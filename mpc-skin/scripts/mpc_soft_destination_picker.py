"""Settings destination picker using the preset browser's list and keyboard."""

from PIL import Image
import mpc_settings_view

from mpc_extra_panels import (
    KEYBOARD_FOOTER_BOUNDS, PRESET_LIST_ROWS, PRESET_ROW_HEIGHT, PRESET_ROW_WIDTH,
    PRESET_SCROLL_HEIGHT, PRESET_SCROLL_WIDTH, PRESET_SCROLL_X, PRESET_SEARCH_FACE,
    PRESET_SEARCH_TEXT_X, PRESET_SELECT_CAPTION, PRESET_SELECTION_BACKGROUND, keyboard_button,
    keyboard_keys, when,
)


FIELD_FACE='soft-destination-field.png'
SEARCH_HIT_FACE='soft-destination-search.png'
LIST_Y=136


def _handle(c,field):
    return f'Parameter {c.byid["ui.softDestinationPicker."+field]}'


def assets(out):
    # The Settings fields and the search bar use transparent touch targets.
    for name,size in ((FIELD_FACE,(368,48)),(SEARCH_HIT_FACE,(1232,48))):
        Image.new('RGBA',size,(0,0,0,1)).save(out/name)


def _value(c,name,handle,bounds,size):
    ui=c.ui
    return ui.entry(name,'Label',ui.label_data('Value','fff4f3ef',size,'left verticallyCentred'),
                    bounds,'No','Show','Always',remap=[('Data',handle)])


def opener(c,slot,left,destination):
    name=f'Soft Knob {slot+1} destination'
    return [
        _value(c,name,f'Parameter {destination}',f'{left+28} 558 320 48',25),
        c.label(f'{name} arrow','v',f'{left+352} 558 24 48',17,'ffaeb0b7',
                align='horizontallyCentred verticallyCentred'),
        keyboard_button(c,f'Choose {name}',slot+1,f'{left+16} 558 368 48',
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
    def confirm_action():
        return ui.action('Enter Pressed','Toggle Switch',confirm)

    def component(name,kind,bounds,*,gate=None,focus='Children',target=None):
        return ui.entry(name,kind,ui.obj(('version',1),('handleName','Data')),
                        bounds,focus,'Hide' if target else 'Show','Always',
                        remap=[('Data',target)] if target else (),invalidating=[gate] if gate else None)

    def button(name,caption,code,bounds,face,*,gate=None):
        label=c.label(name+' caption',caption,bounds,22,'fff4f3ef',
                      align='horizontallyCentred verticallyCentred')
        if gate:when(label,gate,ui)
        return [label,keyboard_button(c,name,code,bounds,command,face,gate=gate)]

    search_children=[
        _value(c,'Destination search text',_handle(c,'searchText'),f'{PRESET_SEARCH_TEXT_X} 0 1064 48',26),
        c.label('Destination keyboard hint','ABC','1148 0 64 48',16,'ffb8bac0',
                align='right verticallyCentred'),
        keyboard_button(c,'Search destinations',4,'0 0 1232 48',command,SEARCH_HIT_FACE,gate=list_gate),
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
            component(name+' current','SoftDestinationHighlight',bounds,focus='No',
                      gate=f'RangedEnabling/129/256/257/{row_handle}'),
            _value(c,name+' label',row_handle,f'16 0 {PRESET_ROW_WIDTH-32} {PRESET_ROW_HEIGHT}',24),
            ui.entry(name+' divider','Separator',
                     ui.obj(('version',1),('colour','ff303236'),('separatorType',1)),
                     f'16 {PRESET_ROW_HEIGHT-2} {PRESET_ROW_WIDTH-32} 1','No','Show','Always'),
        ],[
            ui.action('Mouse Down','Toggle Switch',f"Parameter {c.byid[f'browser.select.{row}']}"),
            ui.action('Double Click','Toggle Switch',f"Parameter {c.byid[f'browser.load.{row}']}"),
            confirm_action(),
        ])
        item=component(name,key,f'0 {row*PRESET_ROW_HEIGHT} {PRESET_ROW_WIDTH} {PRESET_ROW_HEIGHT}',
                       gate=list_gate,focus='Yes',target=cursor)
        when(item,f'NonZero/{row_handle}',ui)
        rows.append(item)
    scroll=_handle(c,'scroll')
    slider=ui.obj(('version',3),('sliderType','TrackAndThumb'),('direction','Vertical'),
                  ('thumbImage','preset-scroll-thumb.png'),('thumbTrackVisible',True),
                  ('revealedImage',''),('handleName',scroll))
    rows.append(ui.entry('Destination scrollbar','Slider',slider,
                         f'{PRESET_SCROLL_X} 0 {PRESET_SCROLL_WIDTH} {PRESET_SCROLL_HEIGHT}',
                         'No','Hide','Always',
                         invalidating=[list_gate,f'RangedEnabling/{PRESET_LIST_ROWS+1}/{count_steps-1}/{count_steps}/{count}']))
    empty=c.label('No destination matches','No matching destinations','0 41 1232 70',23,'ffb8bac0',
                  align='horizontallyCentred verticallyCentred')
    when(empty,f'IndexedEnabling/0/{count_steps}/{count}',ui)
    rows.append(empty)
    select='SoftDestinationSelect'
    c.define(select,[
        c.label('Select destination caption',PRESET_SELECT_CAPTION,'0 0 176 44',22,'fff4f3ef',
                align='horizontallyCentred verticallyCentred'),
    ],[ui.action('Mouse Down','Toggle Switch',confirm),confirm_action()],background='ff303239')
    select_button=component('Select destination',select,'1056 334 176 44',gate=list_gate,
                            focus='Yes',target=cursor)
    when(select_button,f'NonZero/{count}',ui)
    rows.append(select_button)
    c.define('SoftDestinationRows',rows,[])

    keys=keyboard_keys(c,command,'SoftDestinationKeyCaptions','Destination search',
                       'Local/2/softDestinationSymbols')
    keys.extend(button('Done searching destinations','DONE',13,KEYBOARD_FOOTER_BOUNDS['Done'],
                       'preset-key-246-60.png'))
    c.define('SoftDestinationKeyboard',keys,[])

    c.define('SoftDestinationPicker',[
        c.label('Destination picker title','SOFT KNOB DESTINATION','16 10 940 56',28,'fff4f3ef'),
        *button('Close destination picker','CLOSE',5,'1026 10 194 60','preset-key-194-60.png'),
        component('Destination search field','SoftDestinationSearchField','0 74 1232 48'),
        mpc_settings_view.panel(c,'Destination results','SoftDestinationRows',f'0 {LIST_Y} 1232 378',2),
        mpc_settings_view.panel(c,'Destination keyboard','SoftDestinationKeyboard','0 126 1232 390',3),
    ],[],background='ff141517')
    c.children.append(mpc_settings_view.panel(c,'Soft Knob destination picker','SoftDestinationPicker',
                                              '24 88 1232 540',2,3))
