"""Settings destination picker using the preset browser's list and keyboard."""

from PIL import Image

from mpc_extra_panels import (
    KEYBOARD_FOOTER_BOUNDS, PRESET_LIST_ROWS, PRESET_ROW_HEIGHT, PRESET_ROW_TOUCH_FACE, PRESET_ROW_WIDTH,
    PRESET_SCROLL_HEIGHT, PRESET_SCROLL_WIDTH, PRESET_SCROLL_X, PRESET_SEARCH_FACE,
    PRESET_SEARCH_TEXT_X, PRESET_SELECTION_BACKGROUND, keyboard_button, keyboard_keys, when,
)


FIELD_FACE='soft-destination-field.png'
SEARCH_HIT_FACE='soft-destination-search.png'
LIST_Y=136
MODE_STEPS=3


def _handle(c,field):
    return f'Parameter {c.byid["ui.softDestinationPicker."+field]}'


def _mode(c,value):
    return f'IndexedEnabling/{value}/{MODE_STEPS}/{_handle(c,"mode")}'


def closed(c):
    return _mode(c,0)


def assets(out):
    # The label and its panel provide the visible face. These nearly
    # transparent buttons give each row a full-width touch target.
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
    list_gate=_mode(c,1)
    keyboard_gate=_mode(c,2)

    def component(name,kind,bounds,*,gate=None):
        return ui.entry(name,kind,ui.obj(('version',1),('handleName','Data')),
                        bounds,'Children','Show','Always',invalidating=[gate] if gate else None)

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
        visible=f'NonZero/{row_handle}'
        name=f'Destination row {row+1}'
        y=row*PRESET_ROW_HEIGHT
        bounds=f'0 {y} {PRESET_ROW_WIDTH} {PRESET_ROW_HEIGHT}'
        value=_value(c,name+' label',row_handle,f'16 {y} {PRESET_ROW_WIDTH-32} {PRESET_ROW_HEIGHT}',24)
        when(value,visible,ui)
        divider=ui.entry(name+' divider','Separator',
                         ui.obj(('version',1),('colour','ff303236'),('separatorType',1)),
                         f'16 {y+PRESET_ROW_HEIGHT-2} {PRESET_ROW_WIDTH-32} 1','No','Show','Always')
        when(divider,visible,ui)
        rows.extend([
            component(name+' current','SoftDestinationHighlight',bounds,
                      gate=f'RangedEnabling/129/256/257/{row_handle}'),
            value,divider,
            keyboard_button(c,name,16+row,bounds,command,PRESET_ROW_TOUCH_FACE,gate=visible),
        ])
    scroll=_handle(c,'scroll')
    slider=ui.obj(('version',3),('sliderType','TrackAndThumb'),('direction','Vertical'),
                  ('thumbImage','preset-scroll-thumb.png'),('thumbTrackVisible',True),
                  ('revealedImage',''),('handleName',scroll))
    rows.append(ui.entry('Destination scrollbar','Slider',slider,
                         f'{PRESET_SCROLL_X} 0 {PRESET_SCROLL_WIDTH} {PRESET_SCROLL_HEIGHT}',
                         'Yes','Hide','Always',invalidating=[f'NonZero/{_handle(c,"row6")}']))
    empty=c.label('No destination matches','No matching destinations','0 41 1232 70',23,'ffb8bac0',
                  align='horizontallyCentred verticallyCentred')
    when(empty,f'IndexedEnabling/0/257/{_handle(c,"row0")}',ui)
    rows.append(empty)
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
        component('Destination results','SoftDestinationRows',f'0 {LIST_Y} 1232 {PRESET_SCROLL_HEIGHT}',gate=list_gate),
        component('Destination keyboard','SoftDestinationKeyboard','0 126 1232 390',gate=keyboard_gate),
    ],[],background='ff141517')
    # Use the same discrete mode scale as the closed gate on SETTINGS.
    # A nonzero value that still rounds to Closed must never cover the page.
    c.children.append(component('Soft Knob destination picker','SoftDestinationPicker','24 88 1232 540',
                                gate=f'RangedEnabling/1/2/{MODE_STEPS}/{_handle(c,"mode")}'))
