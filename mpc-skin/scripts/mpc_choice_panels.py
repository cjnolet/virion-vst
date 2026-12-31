"""Explicit, paged native option panels for MPC hosts with empty MenuOverlay lists."""
import math
import hashlib
import copy
import re
from PIL import Image,ImageDraw
import mpc_picker_primitives as picker
import mpc_skin_theme as theme

PAGE_SIZE=10
ITEM_SIZE=(592,72)
CLOSE_RECT=(1176,12,64,64)
WHEEL_QLINK_TARGETS={
    'ui.lfo0.waveform','ui.lfo1.waveform',
    'effects.reverbType','effects.delayType','effects.chorusType',
    'effects.distortionType','effects.characterType','effects.atomizerMode','effects.filterBankType',
}


def item_grid(option_count, cell):
    """Lay out paged item cells in the native two-column grid."""
    children=[]
    for index in range(option_count):
        page,slot=divmod(index,PAGE_SIZE)
        column,row=divmod(slot,PAGE_SIZE//2)
        children.extend(cell(index,page,32+624*column,136+82*row))
    return children


def item_button(ui,name,code,bounds,handle,group_size,*,style='row',invalid='Hide',gates=None):
    return picker.command_button(ui,name,code,bounds,handle,f'choice-{style}-on.png',
                                 off=f'choice-{style}-off.png',group_size=group_size,
                                 invalid=invalid,gates=gates)


def close_items(ui,caption,handle,code,group_size):
    bounds=' '.join(map(str,CLOSE_RECT))
    return [caption(*CLOSE_RECT),
            item_button(ui,'Close',code,bounds,handle,group_size,style='close',invalid='Show')]


def item_panel(ui,children,confirm):
    return picker.use_fine_wheel(ui.component_definition(
        picker.toggle_actions(ui,confirm,events=('Enter Pressed',)),children,'ff141517'))


def mount_item_panel(ui,name,kind,cursor,gates):
    return picker.component(ui,name,kind,'0 0 1280 628',target=cursor,
                            focus='Yes',invalid='Hide',gates=gates)


def button_art(size,selected):
    """A shared flat button whose center reveals the native caption below it."""
    width,height=size
    image=Image.new('RGBA',size,(20,21,23,1));draw=ImageDraw.Draw(image)
    draw.rectangle((1,1,width-2,height-2),
        fill=(255,48,74,10) if selected else (98,102,110,2),
        outline=(255,48,74,255) if selected else (98,102,110,230),width=2)
    return image


def install(ui,definitions,tabs,params,label,out,font,*,native_tabs=False):
    def get(node,key,default=None):return next((v for k,v in node if k==key),default)
    def put(node,key,value):
        for pos,(k,_) in enumerate(node):
            if k==key:node[pos]=(k,value);return
        node.append((key,value))
    defs={get(d,'key'):get(d,'value') for d in definitions}
    initial_keys=set(defs)
    def register(key,value):
        definitions.append(ui.obj(('key',key),('value',value)));defs[key]=value
    def define(key,children,actions=(),background='00000000',ignore_mouse=False,*,fine_wheel=False):
        definition=ui.component_definition(list(actions),children,background,ignore_mouse=ignore_mouse)
        if fine_wheel:picker.use_fine_wheel(definition)
        register(key,definition)
    captions={}
    def caption(name,text,x,y,w,h,invalidating=None,centered=False,font_size=None,*,inline=False):
        size=font_size if font_size is not None else 23 if w>200 else 21
        padding=0 if centered else 18
        align=('horizontallyCentred' if centered else 'left')+' verticallyCentred'
        if inline:
            node=label(name,text,f'{x+padding} {y} {w-2*padding} {h}',size,'fff4f3ef',align=align)
            if invalidating:
                bounds=get(node,'bounds')
                put(bounds,'version',2)
                put(bounds,'additionalInvalidatingHandles',invalidating)
            return node
        signature=(text,w,h,centered,size)
        if signature not in captions:
            token=hashlib.sha256(repr(signature).encode()).hexdigest()[:16]
            key='ChoiceCaption'+token;captions[signature]=key
            child=label('caption',text,f'{padding} 0 {w-2*padding} {h}',
                        size,'fff4f3ef',align=align)
            put(get(child,'bounds'),'acceptsHWFocus','No')
            put(get(child,'bounds'),'showWhenDataModelInvalid','Show')
            # Captions are painted first. The translucent native Button above
            # them owns the full hit rectangle, including the text area.
            define(key,[child],ignore_mouse=True)
        return ui.entry(name,captions[signature],ui.obj(('version',1),('handleName','Data')),
                        f'{x} {y} {w} {h}','No','Show','Always',invalidating=invalidating)
    for style,size in [('row',ITEM_SIZE),('page',(100,48)),('close',CLOSE_RECT[2:])]:
        for on in (False,True):button_art(size,on).save(out/f'choice-{style}-{"on" if on else "off"}.png')
    byid={p['id']:i for i,p in enumerate(params)}
    native_table_ids={f'wavetable{osc}.id' for osc in range(2)} if native_tabs else set()
    direct_source_ids=({'source0.algorithm','source1.algorithm','oscillator3Mode'} |
                       native_table_ids |
                       {'source1.wavetable.fmMode','tiModulation.classicFmSource'}) if native_tabs else set()
    def open_handle(index):return f"Parameter {byid['ui.choice.'+params[index]['id']+'.open']}"
    def cursor_handle(index):return f"Parameter {byid['ui.choice.'+params[index]['id']+'.cursor']}"
    def confirm_handle(index):return f"Parameter {byid['ui.choice.'+params[index]['id']+'.confirm']}"
    triggers={};tab_choices=[]
    # Resolve the same handle remappings used by the MPC, including More scenes.
    def visit(children,inherited,found,stack):
        for node in children:
            cd=get(node,'componentData');key=get(cd,'type')
            if key not in defs or key in stack:continue
            remap={get(pair,'key'):get(pair,'value') for pair in get(get(node,'handle remapping'),'map',[])}
            handle=remap.get('Data',inherited)
            if handle=='Data':handle=inherited
            definition=defs[key]
            actions=get(definition,'actions',[])
            if any(get(a,'handler')=='Show Overlay' and get(a,'additionalData')=='menu overlay' for a in actions):
                if not handle or not handle.startswith('Parameter '):raise ValueError('Unresolved selection handle: '+key)
                index=int(handle.split()[-1])
                found.add(index)
                if key in triggers and triggers[key]!=index:raise ValueError('Ambiguous selection component: '+key)
                triggers[key]=index
            visit(get(definition,'componentsData',[]),handle,found,stack|{key})
    for tab in tabs:
        found=set();visit(get(get(tab,'componentDefinition'),'componentsData',[]),None,found,set())
        tab_choices.append(found)
    page_widths={100}
    for index in set().union(*tab_choices):
        choices=params[index].get('menuChoices',params[index].get('choices',['Off','On']))
        count=math.ceil(len(choices)/PAGE_SIZE)
        if count>1:page_widths.add(min(100,(1200-12*(count-1))//count))
    for width in sorted(page_widths-{100}):
        if width<1:raise ValueError('Too many choice pages to fit the native page row')
        for on in (False,True):button_art((width,48),on).save(out/f'choice-page-{width}-{"on" if on else "off"}.png')
    for key,index in triggers.items():
        actions=get(defs[key],'actions');new=[]
        for action in actions:
            if key.startswith('MatrixSelector') and get(action,'onAction')=='Enter Pressed':
                new.append(ui.action('Enter Pressed','Toggle Switch',confirm_handle(index)))
            elif get(action,'handler')=='Show Overlay' and get(action,'additionalData')=='menu overlay':
                # All tap, double-tap and Enter paths open the same concrete panel.
                new.append(ui.action(get(action,'onAction'),'Toggle Switch',open_handle(index)))
            else:new.append(action)
        put(defs[key],'actions',new)
    # Keep the real selector's readouts and touch actions bound to the actual
    # parameter. Its focusable parent edits only the UI cursor. Clone subtrees
    # before removing hardware focus so shared definitions elsewhere are safe.
    sources=copy.deepcopy(defs)
    clones={};wrappers={};serial=0
    def unfocused(key,index,stack):
        nonlocal serial
        signature=(key,index)
        if signature in clones:return clones[signature]
        if key in stack:raise ValueError('Recursive selector component: '+key)
        value=copy.deepcopy(sources[key])
        if native_tabs and triggers.get(key)==index and params[index]['id'] in WHEEL_QLINK_TARGETS:
            # Focus the bank of the actual control before opening its wheel picker.
            get(value,'actions').insert(0,ui.action('Mouse Down','Q-Link','Data'))
        for node in get(value,'componentsData',[]):
            put(get(node,'bounds'),'acceptsHWFocus','No')
            component=get(node,'componentData');kind=get(component,'type')
            if kind in sources:put(component,'type',unfocused(kind,index,stack|{key}))
        clone=f'WheelOriginal{serial}--{key}';serial+=1;clones[signature]=clone
        definitions.append(ui.obj(('key',clone),('value',value)));defs[clone]=value
        return clone
    def wheel_selector(node,index):
        nonlocal serial
        component=get(node,'componentData');key=get(component,'type')
        bounds=get(node,'bounds');_,_,width,height=get(bounds,'bounds').split()
        signature=(key,index,width,height,get(component,'name'))
        if signature not in wrappers:
            original=copy.deepcopy(node)
            put(get(original,'componentData'),'type',unfocused(key,index,set()))
            original_bounds=get(original,'bounds')
            put(original_bounds,'bounds',f'0 0 {width} {height}')
            put(original_bounds,'acceptsHWFocus','No')
            if any(k=='additionalInvalidatingHandles' for k,v in original_bounds):
                put(original_bounds,'additionalInvalidatingHandles',[])
            remap=get(original,'handle remapping');mapping=get(remap,'map')
            mapping[:]=[pair for pair in mapping if get(pair,'key')!='Data']
            mapping.append(ui.obj(('key','Data'),('value',f'Parameter {index}')))
            focus=ui.entry('wheel focus','Focus',ui.focus_data('ffed2443'),
                           f'0 0 {width} {height}','No','Show','WhenFocussed')
            wrapper=f'WheelSelector{serial}';serial+=1;wrappers[signature]=wrapper
            define(wrapper,[original,focus],[ui.action('Enter Pressed','Toggle Switch',confirm_handle(index))],
                   fine_wheel=True)
        result=copy.deepcopy(node);data=get(result,'componentData')
        put(data,'name','Wheel selector: '+get(component,'name'))
        put(data,'type',wrappers[signature])
        put(data,'data',ui.obj(('version',1),('handleName','Data')))
        put(result,'handle remapping',ui.obj(('version',1),('map',[
            ui.obj(('key','Data'),('value',cursor_handle(index)))])))
        put(get(result,'bounds'),'acceptsHWFocus','Yes')
        return result
    transformed=set()
    def wrap(children,stack):
        for position,node in enumerate(children):
            key=get(get(node,'componentData'),'type')
            if key in triggers:
                # Native source selectors keep their real parameter/focus and
                # direct open action. Explicit option panels still provide
                # labels, cursor browsing, Enter confirmation and tap-to-close.
                if params[triggers[key]]['id'] not in direct_source_ids and not key.startswith('MatrixSelector'):
                    children[position]=wheel_selector(node,triggers[key])
            elif key in sources and key not in transformed:
                if key in stack:raise ValueError('Recursive selector parent: '+key)
                transformed.add(key)
                wrap(get(defs[key],'componentsData',[]),stack|{key})
    for tab in tabs:wrap(get(get(tab,'componentDefinition'),'componentsData',[]),set())
    highlight='ChoiceBrowseHighlight'
    define(highlight,[],background='ff34373d',ignore_mouse=True)
    def option_rows(choices,count,value_handle,page_handle,wheel_handle,*,value_count=None,menu_values=None,compact=False):
        def cell(option,page,x,y):
            width,height=ITEM_SIZE
            bounds=f'{x} {y} {width} {height}'
            invalidating=[f'IndexedEnabling/{page}/{max(2,count)}/{page_handle}'] if count>1 else None
            value=menu_values[option] if menu_values else option
            name=f'Option {option} | {choices[option]}'
            browsing=list(invalidating or [])+[f'IndexedEnabling/{option}/{len(choices)}/{wheel_handle}']
            children=[]
            if not compact:
                children.append(picker.component(ui,name+' browse highlight',highlight,bounds,
                                                 target=wheel_handle,gates=browsing))
            children.append(picker.divider(ui,name+' browse marker',f'{x+4} {y+6} 3 60',
                                           colour='fff4f3ef',vertical=True,gates=browsing))
            children.append(caption(name+' caption',choices[option],x,y,width,height,invalidating,inline=compact))
            children.append(item_button(ui,name,value,bounds,value_handle,value_count or len(choices),
                                        gates=invalidating))
            return children

        rows=item_grid(len(choices),cell)
        if count>1:
            width=min(100,(1200-12*(count-1))//count)
            for page in range(count):
                x=40+(width+12)*page
                name=f'Option page {page+1}'
                style='page' if width==100 else f'page-{width}'
                rows.append(caption(name+' caption',str(page+1),x,560,width,48,centered=True,inline=compact))
                rows.append(item_button(ui,name,page,f'{x} 560 {width} 48',page_handle,count,
                                        style=style,invalid='Show'))
        return rows

    shared_options={}
    for index in sorted(set().union(*tab_choices)):
        p=params[index];identity=p['id'];choices=p.get('menuChoices',p.get('choices',['Off','On']))
        if len(choices)<2:raise ValueError('Selection requires at least two labels')
        # The 100-option overlays are mounted with their tabs even while
        # hidden. Direct labels and one cursor marker avoid two components
        # per option without changing the real parameter or wheel binding.
        count=math.ceil(len(choices)/PAGE_SIZE);opened=open_handle(index)
        page_handle=f"Parameter {byid['ui.choice.'+identity+'.page']}"
        wheel_handle=cursor_handle(index)
        value_handle=f'Parameter {index}'
        title={'filter1Mode':'FILTER 1 MODE','filter2Mode':'FILTER 2 MODE'}.get(identity,theme.title(p))
        children=[label('title',title,'38 16 920 48',25,'fff4f3ef'),
            label('instruction','TURN WHEEL TO BROWSE · PRESS TO APPLY · TAP AN OPTION TO APPLY','40 94 1192 30',16)]
        close=close_items(ui,lambda x,y,w,h: caption('Close caption','×',x,y,w,h,centered=True,font_size=32),
                          opened,1,1)
        native_matrix=re.fullmatch(r'matrix[0-5]\.(?:source|target[0-2]\.destination)',identity)
        soft_label=identity.startswith('tiModulation.softName')
        if native_matrix or identity.startswith('ui.tiMatrix.') or soft_label:
            # Each shell retains its own title, close action and wheel focus.
            group='SoftKnob' if soft_label else 'Modulation'
            value_count=p.get('menuValueCount',len(choices))
            menu_values=p.get('menuValues')
            signature=(group,tuple(choices),value_count,tuple(menu_values or ()))
            if signature not in shared_options:
                body=f'{group}ChoiceOptions{len(shared_options)}'
                define(body,option_rows(choices,count,'ChoiceValue','ChoicePage','ChoiceCursor',
                                        value_count=value_count,menu_values=menu_values))
                shared_options[signature]=body
            children.append(ui.entry('Shared options',shared_options[signature],
                ui.obj(('version',1),('handleName','Data')),'0 0 1280 628','No','Show','Always',
                remap=[('Data',wheel_handle),('ChoiceValue',value_handle),
                       ('ChoicePage',page_handle),('ChoiceCursor',wheel_handle)]))
            children.extend(close)
        else:
            children.extend(close)
            children.extend(option_rows(choices,count,value_handle,page_handle,wheel_handle,
                                        value_count=p.get('menuValueCount'),menu_values=p.get('menuValues'),
                                        compact=identity in native_table_ids))
        panel=f'ChoicePanel{index}'
        register(panel,item_panel(ui,children,confirm_handle(index)))
    for tab,indices in zip(tabs,tab_choices):
        children=get(get(tab,'componentDefinition'),'componentsData')
        for index in sorted(indices):
            invalidating=[f'IndexedEnabling/1/2/{open_handle(index)}']
            identity=params[index]['id']
            if identity.startswith('ui.tiMatrix.'):
                available=byid[identity+'.available']
                invalidating.append(f'IndexedEnabling/1/2/Parameter {available}')
            children.append(mount_item_panel(ui,'Selection options',f'ChoicePanel{index}',
                                             cursor_handle(index),invalidating))
    # Insert generated dependencies before their first original parent while
    # retaining the order (and duplicate-key behavior) of existing definitions.
    added=set(defs)-initial_keys;entries={get(item,'key'):item for item in definitions}
    ordered=[];emitted=set()
    def emit(key,stack):
        if key not in added or key in emitted:return
        if key in stack:raise ValueError('Recursive wheel component: '+key)
        for node in get(defs[key],'componentsData',[]):emit(get(get(node,'componentData'),'type'),stack|{key})
        ordered.append(entries[key]);emitted.add(key)
    for item in definitions:
        key=get(item,'key')
        if key in added:continue
        for node in get(get(item,'value'),'componentsData',[]):emit(get(get(node,'componentData'),'type'),set())
        ordered.append(item)
    for item in definitions:emit(get(item,'key'),set())
    definitions[:]=ordered
    # Every selector uses the same explicit, labeled native choice panel.
    return sorted(set().union(*tab_choices))
