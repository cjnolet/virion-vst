"""Native MPC widgets used by list pickers and paged item selectors.

Pickers supply their own handles and gesture actions. These builders keep
the focus, binding, and rendering conventions in one place.
"""


PICKER_CLOSE_BOUNDS=(1152,0,64,64)
PICKER_CLOSE_CAPTION='×'
PICKER_CLOSE_FONT=36
PICKER_CLOSE_FILL='#303239'
ROW_TOUCH_FACE='soft-destination-row.png'
SEARCH_HIT_FACE='soft-destination-search.png'
_KEY_SIZE=(112,60)
_KEYBOARD_ROWS=(('1234567890',11),('QWERTYUIOP',11),('ASDFGHJKL',72),('ZXCVBNM',133))
_SYMBOL_ROWS=(('-_/+.!?&()',11),("'\":;,@#$%*",11),('[]{}^~=',133))
_KEYBOARD_FOOTER=(('Symbols',11,160),('Space',180,582),('Clear',771,194),('Done',974,246))
KEYBOARD_FOOTER_BOUNDS={name:f'{x} 330 {width} 60' for name,x,width in _KEYBOARD_FOOTER}
_KEYBOARD_BACKSPACE=(986,234)
KEYBOARD_ASSET_SIZES=(_KEY_SIZE,(_KEYBOARD_BACKSPACE[1],60),
                      *((width,60) for _,_,width in _KEYBOARD_FOOTER))


def use_fine_wheel(definition):
    """Make the MPC use the cursor's single-item increment without Shift."""
    for index, (key, _) in enumerate(definition):
        if key == 'disableCoarseDataWheel':
            definition[index] = (key, True)
            return definition
    raise ValueError('Expected an MPC custom component with a wheel setting')


def component(ui, name, kind, bounds, *, target=None, focus='No', invalid='Show', gates=None):
    remap=[('Data',target)] if target else ()
    return ui.entry(name,kind,ui.obj(('version',1),('handleName','Data')),bounds,
                    focus,invalid,'Always',remap=remap,invalidating=gates)


def list_row(ui, name, kind, bounds, cursor, *, gates):
    return component(ui,name,kind,bounds,target=cursor,focus='Yes',invalid='Hide',gates=gates)


def value_label(ui, name, handle, bounds, size, *, colour='fff4f3ef', align='left verticallyCentred'):
    return ui.entry(name,'Label',ui.label_data('Value',colour,size,align),bounds,
                    'No','Show','Always',remap=[('Data',handle)])


def divider(ui, name, bounds, *, colour='ff303236', vertical=False, gates=None):
    return ui.entry(name,'Separator',
                    ui.obj(('version',1),('colour',colour),('separatorType',0 if vertical else 1)),
                    bounds,'No','Show','Always',invalidating=gates)


def scrollbar(ui, name, handle, bounds, *, gates=None):
    data=ui.obj(('version',3),('sliderType','TrackAndThumb'),('direction','Vertical'),
                ('thumbImage','preset-scroll-thumb.png'),('thumbTrackVisible',True),
                ('revealedImage',''),('handleName',handle))
    return ui.entry(name,'Slider',data,bounds,'No','Hide','Always',invalidating=gates)


def command_button(ui, name, code, bounds, handle, on, *, off=None, group_size=128,
                   focus='No', invalid='Hide', gates=None):
    data=ui.button_data(on,on if off is None else off,code,group_size)
    return ui.entry(name,'Button',data,bounds,focus,invalid,'Always',
                    remap=[('Data',handle)],invalidating=gates)


def toggle_actions(ui, handle, events=('Mouse Down','Enter Pressed')):
    return [ui.action(event,'Toggle Switch',handle) for event in events]


def when(node,handle,ui):
    bounds=next(v for k,v in node if k=='bounds')
    for i,(key,value) in enumerate(bounds):
        if key=='version':bounds[i]=(key,2)
    # Conditional gates apply independently of the component's own binding.
    # Static images and labels must keep Show when they expose no Data handle.
    for i,(key,value) in enumerate(bounds):
        if key=='additionalInvalidatingHandles':bounds[i]=(key,value+[handle]);break
    else:bounds.append(('additionalInvalidatingHandles',[handle]))


def keyboard_button(c,name,command,bounds,handle,face,*,gate=None,focus='No'):
    return command_button(c.ui,name,command,bounds,handle,face,focus=focus,
                          gates=[gate] if gate else None)

def keyboard_keys(c,command_handle,caption_name,key_name,symbol_mode,*,save_code=None):
    """Build the touch keys and captions shared by both on-screen editors."""
    ui=c.ui
    keys=[];captions=[]
    letters_gate=f'IndexedEnabling/0/2/{symbol_mode}'
    symbols_gate=f'IndexedEnabling/1/2/{symbol_mode}'

    def key(caption,command,bounds,*,gate=None,font_size=26):
        name=key_name+' key '+caption
        width,height=map(int,bounds.split()[2:])
        face=f'preset-key-{width}-{height}.png'
        text=c.label(name+' caption',caption,bounds,font_size,'fff4f3ef',
                     align='horizontallyCentred verticallyCentred')
        if gate:when(text,gate,ui)
        captions.append(text)
        keys.append(keyboard_button(c,name,command,bounds,command_handle,face,gate=gate))

    def key_row(characters,x,row,gate=None):
        width,height=_KEY_SIZE
        for col,character in enumerate(characters):
            key(character,ord(character),f'{x+(width+10)*col} {62+67*row} {width} {height}',gate=gate)

    for row,(letters,x) in enumerate(_KEYBOARD_ROWS):
        key_row(letters,x,row,letters_gate if row else None)
    for row,(symbols,x) in enumerate(_SYMBOL_ROWS,start=1):
        key_row(symbols,x,row,symbols_gate)
    backspace_x,backspace_width=_KEYBOARD_BACKSPACE
    key('BACKSPACE',8,f'{backspace_x} 263 {backspace_width} 60',font_size=22)

    footer=KEYBOARD_FOOTER_BOUNDS
    mode_bounds=footer['Symbols']
    for caption,gate in (('#+=',letters_gate),('ABC',symbols_gate)):
        label=c.label(key_name+' mode '+caption,caption,mode_bounds,24,'fff4f3ef',
                      align='horizontallyCentred verticallyCentred')
        when(label,gate,ui)
        captions.append(label)
    mode_face='preset-key-160-60.png'
    keys.append(ui.entry(key_name+' symbols','Button',ui.button_data(mode_face,mode_face,1,1),
                         mode_bounds,'No','Show','Always',remap=[('Data',symbol_mode)]))
    key('SPACE',32,footer['Space'],font_size=22)
    key('CLEAR',127,footer['Clear'],font_size=22)
    if save_code is not None:key('SAVE',save_code,footer['Done'],font_size=24)
    c.define(caption_name,captions,[],ignore_mouse=True)
    layer=ui.entry(caption_name,caption_name,ui.obj(('version',1),('handleName','Data')),
                   '0 0 1232 390','No','Show','Always')
    return [layer,*keys]


def labeled_command(c, name, caption, code, bounds, handle, face, *, size=22,
                    colour='fff4f3ef', gate=None):
    label=c.label(name+' caption',caption,bounds,size,colour,
                  align='horizontallyCentred verticallyCentred')
    if gate:when(label,gate,c.ui)
    return [label,keyboard_button(c,name,code,bounds,handle,face,gate=gate)]


def list_close(c, name, kind, handle, *, command=None, button_name=None, gate=None, invalid='Show'):
    x,y,width,height=PICKER_CLOSE_BOUNDS
    inner=f'0 0 {width} {height}'
    children=[c.label('Close caption',PICKER_CLOSE_CAPTION,inner,PICKER_CLOSE_FONT,'fff4f3ef',
                      align='horizontallyCentred verticallyCentred')]
    if command is None:
        actions=toggle_actions(c.ui,handle,('Mouse Down',))
    else:
        children.append(keyboard_button(c,button_name,command,inner,handle,ROW_TOUCH_FACE,gate=gate))
        actions=[]
    c.define(kind,children,actions,background='ff'+PICKER_CLOSE_FILL[1:])
    return component(c.ui,name,kind,f'{x} {y} {width} {height}',target=gate or handle,
                     invalid=invalid,
                     gates=[gate] if gate else None)
