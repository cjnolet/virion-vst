"""Native LFO/FX cards, arp steps and modulation dropdown list widgets."""

ARP_SETTINGS=(
    'arpeggiator.mode','arpeggiator.clock','arpeggiator.octaves','arpeggiator.hold',
    'arpeggiator.noteLength','arpeggiator.swing','arpeggiator.userLength','arpeggiator.pattern')
from PIL import Image,ImageDraw
import mpc_skin_theme as theme
import mpc_effects
from mpc_choice_panels import button_art
from mpc_parameter_catalog import BROWSER_CURRENT_CATEGORIES
from itertools import product
from math import cos, pi, sin

WHITE='#f4f3ef';MUTED='#aeb0b7';RED='#ed2443';PANEL='#212225';EDGE='#393b40'
PRESET_STEPPERS=(('Previous preset',1,328,-1),('Next preset',2,1200,1))
PRESET_HEADER_Y=86
PRESET_HEADER_HEIGHT=60
PRESET_HEADER_TITLE_HEIGHT=24
PRESET_FAVORITE_X=392
PRESET_FAVORITE_TINT='#ffcf67'
PRESET_SEARCH_FACE='preset-search-box.png'
PRESET_SEARCH_TEXT_X=54
PRESET_LIST_ROWS=7
PRESET_LIST_TOP=64
PRESET_ROW_HEIGHT=46
PRESET_SCROLL_X=1184
PRESET_ROW_WIDTH=PRESET_SCROLL_X
PRESET_SCROLL_WIDTH=48
PRESET_SCROLL_HEIGHT=PRESET_LIST_ROWS*PRESET_ROW_HEIGHT
PRESET_SCROLL_HINT='SCROLLBAR OR WHEEL  ·  DOUBLE-TAP TO LOAD'
PRESET_SELECTION_BACKGROUND='#34373d'
PRESET_SELECT_BOUNDS=(1056,390,176,44)
PRESET_SELECT_CAPTION='Select'
PRESET_CATEGORY_HEADER='Filter presets'
PRESET_CATEGORY_HINT='SCROLLBAR OR WHEEL  ·  TAP OR PRESS TO TOGGLE'
PRESET_CATEGORY_DONE='Done'
PRESET_CATEGORY_SELECTION_FACE='preset-category-selection.png'
PRESET_ROW_TOUCH_FACE='soft-destination-row.png'
PRESET_KEY_SIZE=(112,60)
PRESET_KEYBOARD_ROWS=(('1234567890',11),('QWERTYUIOP',11),('ASDFGHJKL',72),('ZXCVBNM',133))
PRESET_SYMBOL_ROWS=(('-_/+.!?&()',11),("'\":;,@#$%*",11),('[]{}^~=',133))
PRESET_KEYBOARD_FOOTER=(('Symbols',11,160),('Space',180,582),('Clear',771,194),('Done',974,246))
KEYBOARD_FOOTER_BOUNDS={name:f'{x} 330 {width} 60' for name,x,width in PRESET_KEYBOARD_FOOTER}
PRESET_KEYBOARD_BACKSPACE=(986,234)


def preset_step_arrow(draw,x,y,direction):
    draw.line([(x-direction*4,y-10),(x+direction*6,y),(x-direction*4,y+10)],
              fill=WHITE,width=4,joint='curve')

def preset_favorite_face(selected):
    return 'preset-favorite-filled.png' if selected else 'preset-favorite-outline.png'


def arp_step_geometry(page):
    start,stop=page.get('arp_steps',(0,32))
    banked='arp_steps' in page
    for step in range(start,stop):
        yield step,28+76*(step%16),208 if banked else 208+194*(step//16),256 if banked else 112

# Legacy single-root FX pages.
FX_STAGES = [
    [('REVERB', ['reverbSize','reverbDamping','reverbMix','reverbMode','reverbType','reverbPredelayMs','reverbSync','reverbBeats','reverbColor','reverbFeedback']),
     ('DELAY', ['delaySeconds','delayFeedback','delayMix','delaySync','delayBeats','delayType','delayMode','tapeRatio','tapeLeftClock','tapeRightClock','delayModRateHz','delayModDepthMs','delayWaveform','delayBandwidthHz','delayColor']),
     ('CHORUS', ['chorusRateHz','chorusDepthMs','chorusMix','chorusType','chorusWaveform','chorusDelayMs','chorusFeedback','chorusSecondaryMix','chorusBalance','chorusCrossoverHz','phaserStages','phaserMix','phaserRateHz','phaserDepth','phaserFrequencyHz','phaserFeedback','phaserSpread'])],
    [('DISTORTION & ANALOG COLORATION', ['drive','distortionMix','distortionType','distortionHighCutHz','distortionTreble','distortionTone','distortionQuality','characterType','characterAmount','characterTuneHz']),
     ('ATOMIZER', ['atomizerMode','atomizerMix','atomizerBeats','atomizerReverse','atomizerFreeze','atomizerTranspose','atomizerGate']),
     ('EQ', ['eqLowGainDb','eqLowFrequencyHz','eqMidGainDb','eqMidFrequencyHz','eqMidQ','eqHighGainDb','eqHighFrequencyHz'])]
]
for _stage in FX_STAGES:
    for _title,_keys in _stage:
        _keys[:0]=({'REVERB':['reverbEnabled'],'DELAY':['delayEnabled'],
                   'CHORUS':['chorusEnabled','phaserEnabled'],
                   'DISTORTION & ANALOG COLORATION':['distortionEnabled','characterEnabled'],
                   'ATOMIZER':['atomizerEnabled'],'EQ':['eqEnabled']}[_title])

FX_FILTER_BANK=('FILTER BANK', ['filterBankEnabled','filterBankType',*mpc_effects.FILTER_BANK_CONTROLS])

NATIVE_FX_PAGES = (
    ('REVERB / DELAY', ('REVERB', 'DELAY')),
    ('CHORUS / PHASER', ('CHORUS', 'PHASER')),
    ('DISTORTION / COLORIZER', ('DISTORTION', 'ANALOG COLORIZER')),
    ('ATOMIZER / FILTER BANK', ('ATOMIZER', 'FILTER BANK')),
)
FX_SWITCH_OFF = 'fx-switch-off.png'
FX_SWITCH_ON = 'fx-switch-on.png'


def native_fx_keys(groups):
    keys = []
    for title in groups:
        selector, cases = mpc_effects.panel_cases(title, separate=True)
        if selector:
            keys.append(selector)
        for items in cases.values():
            for item in items:
                keys.extend(item if isinstance(item, tuple) else (item,))
    return ['effects.' + key for key in dict.fromkeys(keys)]


def effect_control_uses_menu(parameter):
    # Stages uses integer detents and the standard knob's value readout.
    return parameter['id']!='effects.phaserStages' and (
        parameter['kind']=='choice' or bool(parameter.get('menuChoices')))


def fx_caption(key):
    if key.endswith('Enabled'):
        return {'filterBank':'FILTER BANK','character':'COLORATION','eq':'EQ'}.get(key[:-7],key[:-7].upper())+' ON'
    aliases={'reverbType':'ROOM PRESET','chorusType':'ALGORITHM','delayType':'ALGORITHM','delayMode':'MODE / PATTERN','characterType':'COLORATION','distortionType':'ALGORITHM','drive':'DRIVE','distortionMix':'MIX','delaySeconds':'TIME','chorusRateHz':'RATE','chorusDepthMs':'DEPTH','chorusMix':'MIX','reverbSize':'SIZE','reverbDamping':'DAMPING','reverbMix':'MIX'}
    if key in aliases:return aliases[key]
    import re
    key=re.sub(r'^(reverb|chorus|delay|distortion|atomizer|eq)', '', key)
    key=re.sub(r'(Hz|Ms|Db)$','',key)
    return re.sub(r'([a-z])([A-Z])',r'\1 \2',key).upper()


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
    ui=c.ui
    return ui.entry(name,'Button',ui.button_data(face,face,command,128),
                    bounds,focus,'Hide','Always',remap=[('Data',handle)],
                    invalidating=[gate] if gate else None)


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
        width,height=PRESET_KEY_SIZE
        for col,character in enumerate(characters):
            key(character,ord(character),f'{x+(width+10)*col} {62+67*row} {width} {height}',gate=gate)

    for row,(letters,x) in enumerate(PRESET_KEYBOARD_ROWS):
        key_row(letters,x,row,letters_gate if row else None)
    for row,(symbols,x) in enumerate(PRESET_SYMBOL_ROWS,start=1):
        key_row(symbols,x,row,symbols_gate)
    backspace_x,backspace_width=PRESET_KEYBOARD_BACKSPACE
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


def browser(c):
    ui=c.ui
    b=c.byid
    open_handle=f"Parameter {b['ui.presets.open']}"
    search_open=f"Parameter {b['ui.presets.searchOpen']}"
    search_command=f"Parameter {b['browser.searchCommand']}"
    categories_open=f"Parameter {b['ui.presets.categoriesOpen']}"
    cursor=b['browser.cursor']
    cursor_handle=f'Parameter {cursor}'
    confirm=f"Parameter {b['browser.confirm']}"
    category_cursor=b['ui.presets.categoryCursor']
    category_cursor_handle=f'Parameter {category_cursor}'
    category_confirm=f"Parameter {b['ui.presets.categoryConfirm']}"
    selection=f"Parameter {b['visual.browserSelectionRow']}"
    count_handle=f"Parameter {b['browser.count']}"
    count_steps=int(c.params[b['browser.count']]['max'])+1
    favorite=f"Parameter {b['visual.browserFavorite']}"
    favorites_filter=f"Parameter {b['browser.favoritesFilter']}"
    favorites_off=f'IndexedEnabling/0/2/{favorites_filter}'
    favorites_on=f'IndexedEnabling/1/2/{favorites_filter}'
    categories_closed='IndexedEnabling/0/2/'+categories_open
    list_gate='IndexedEnabling/0/2/'+search_open
    keyboard_gate='IndexedEnabling/1/2/'+search_open

    def toggle(handle):
        return [ui.action(event,'Toggle Switch',handle) for event in ('Mouse Down','Enter Pressed')]

    def bank_and_toggle(event,handle):
        actions=[ui.action(event,'Q-Link',f"Parameter {b['ui.qlink.8']}")] if c.page.get('main_overview') else []
        return [*actions,ui.action(event,'Toggle Switch',handle)]

    def entry(index,key,kids,bounds,actions,*,background='00000000',background_image=''):
        c.define(key,kids,actions,background=background,background_image=background_image)
        return ui.entry(key,key,ui.obj(('version',1),('handleName','Data')),
                        bounds,'Yes','Show','Always',remap=[('Data',f'Parameter {index}')])

    def list_scrollbar(name,handle,*,gates=None):
        slider=ui.obj(('version',3),('sliderType','TrackAndThumb'),('direction','Vertical'),
                      ('thumbImage','preset-scroll-thumb.png'),('thumbTrackVisible',True),
                      ('revealedImage',''),('handleName',f'Parameter {handle}'))
        return ui.entry(name,'Slider',slider,
                        f'{PRESET_SCROLL_X} {PRESET_LIST_TOP} {PRESET_SCROLL_WIDTH} {PRESET_SCROLL_HEIGHT}',
                        'No','Hide','Always',invalidating=gates)

    category=b['browser.categories']
    category_summary=f'Parameter {b["browser.categorySummary"]}'
    ordinary_categories=f'NonZero/{category_summary}'
    category_value=ui.entry('value','Label',ui.label_data('Value','fff4f3ef',28,'left verticallyCentred'),
                            '14 24 230 36','No','Show','Always',remap=[('Data',category_summary)])
    favorites_value=c.label('Favorites filter','Favorites','14 24 110 36',24,'ffffcf67',
                            align='left verticallyCentred')
    favorites_suffix=c.label('Other categories active','+ categories','124 24 120 36',20,'fff4f3ef',
                             align='left verticallyCentred')
    when(category_value,favorites_off,ui)
    when(favorites_value,favorites_on,ui)
    when(favorites_suffix,favorites_on,ui)
    when(favorites_suffix,ordinary_categories,ui)
    c.children.append(entry(category_cursor,'BrowserCategory',[
        c.label('title','CATEGORIES','14 0 252 24',20,align='left verticallyCentred'),
        category_value,favorites_value,favorites_suffix,
        c.label('arrow','v','246 24 24 36',20,'fff4f3ef',align='horizontallyCentred verticallyCentred')],
        f'24 {PRESET_HEADER_Y} 280 {PRESET_HEADER_HEIGHT}',[ui.action('Mouse Down','Toggle Switch',categories_open),
                         ui.action('Enter Pressed','Toggle Switch',category_confirm)],background='ff212225'))
    for selected,name in ((False,'Favorite current preset'),(True,'Unfavorite current preset')):
        face=preset_favorite_face(selected)
        c.children.append(ui.entry(name,'Button',ui.button_data(face,face,3,128),
                                   f'{PRESET_FAVORITE_X} 88 56 56','No','Hide','Always',
                                   remap=[('Data',search_command)],
                                   invalidating=[f'IndexedEnabling/{int(selected)}/2/{favorite}']))
    count=ui.entry('Preset count','Label',ui.label_data('Value','ffb8bac0',22,'right verticallyCentred'),
                   '416 0 260 24','No','Show','Always',remap=[('Data',count_handle)])
    when(count,'IndexedEnabling/0/2/'+open_handle,ui)
    current_category=f'Parameter {b[BROWSER_CURRENT_CATEGORIES]}'
    current_origin=c.label('Preset origin','User','284 24 52 36',22,'ffaeb0b7',align='right verticallyCentred')
    when(current_origin,f'IndexedEnabling/1/2/{current_category}',ui)
    c.children.append(entry(cursor,'BrowserCurrent',[
        c.label('title','PRESET','14 0 396 24',20,align='left verticallyCentred'),
        ui.entry('value','Label',ui.label_data('Value','fff4f3ef',29,'left verticallyCentred'),
                 '14 24 264 36','No','Show','Always',
                 remap=[('Data',f"Parameter {b['browser.current']}")]),
        current_origin,
        ui.entry('Preset categories','Label',ui.label_data('Value','ffaeb0b7',23,'right verticallyCentred'),
                 '342 24 344 36','No','Show','Always',
                 remap=[('Data',current_category)]),
        count,
        c.label('arrow','v','698 24 24 36',20,'fff4f3ef',align='horizontallyCentred verticallyCentred')],
        f'456 {PRESET_HEADER_Y} 736 {PRESET_HEADER_HEIGHT}',[*bank_and_toggle('Mouse Down',open_handle),
                         *bank_and_toggle('Enter Pressed',confirm)]))
    for name,command,x,_ in PRESET_STEPPERS:
        face=f'preset-step-{command}.png'
        bounds=f'{x} 88 56 56'
        if c.page.get('main_overview'):
            step=b['browser.previous' if command==1 else 'browser.next']
            handle=f'Parameter {step}'
            # A Button child consumes the tap. Put the art on the component
            # so the same touch selects MAIN's bank before loading a preset.
            c.children.append(entry(b['ui.qlink.8'],name,[],bounds,
                [*bank_and_toggle('Mouse Down',handle),*bank_and_toggle('Enter Pressed',handle)],
                background_image=face))
        else:
            c.children.append(ui.entry(name,'Button',ui.button_data(face,face,command,128),
                                   bounds,'No','Hide','Always',
                                   remap=[('Data',search_command)]))
    for x,w in [(24,280),(456,736)]:
        c.draw.rounded_rectangle((x,PRESET_HEADER_Y,x+w,PRESET_HEADER_Y+PRESET_HEADER_HEIGHT),
                                 radius=7,fill=PANEL,outline=EDGE)
    c.slots.append(dict(index=category,x=24,y=PRESET_HEADER_Y,w=280,h=PRESET_HEADER_HEIGHT,style='browser'))

    search=entry(b['browser.searchText'],'PresetSearchBox',[
        c.label('Search text',None,f'{PRESET_SEARCH_TEXT_X} 0 1064 48',26,'fff4f3ef','Value'),
        c.label('Keyboard hint','ABC','1148 0 64 48',16,'ffb8bac0',align='right verticallyCentred')],
        '0 4 1232 48',toggle(search_open),background_image=PRESET_SEARCH_FACE)
    nodes=[search]
    c.define('PresetRowHighlight',[],[],background='ff'+PRESET_SELECTION_BACKGROUND[1:],ignore_mouse=True)
    for row in range(PRESET_LIST_ROWS):
        index=b[f'browser.row.{row}']
        select=b[f'browser.select.{row}']
        load=b[f'browser.load.{row}']
        y=PRESET_LIST_TOP+PRESET_ROW_HEIGHT*row
        key=f'BrowserRow{row}'
        row_handle=f'Parameter {index}'
        row_category=f"Parameter {b[f'visual.browserRowCategory.{row}']}"
        row_bounds=f'0 0 {PRESET_ROW_WIDTH} {PRESET_ROW_HEIGHT}'
        origin=c.label('preset origin','User','744 0 52 44',20,'ffaeb0b7',align='right verticallyCentred')
        when(origin,f'IndexedEnabling/1/2/{row_category}',ui)
        kids=[ui.entry('preset selection highlight','PresetRowHighlight',ui.obj(('version',1),('handleName','Data')),
                       row_bounds,'No','Show','Always',
                       invalidating=[f'IndexedEnabling/{row+1}/{PRESET_LIST_ROWS+1}/{selection}']),
              ui.entry('preset name','Label',ui.label_data('Value','fff4f3ef',23),
                       '16 0 690 44','No','Show','Always',remap=[('Data',row_handle)]),
              origin,
              ui.entry('preset category','Label',ui.label_data('Value','ffaeb0b7',20,'right verticallyCentred'),
                       '812 0 356 44','No','Show','Always',remap=[('Data',row_category)]),
              ui.entry('preset divider','Separator',
                       ui.obj(('version',1),('colour','ff303236'),('separatorType',1)),
                       f'16 44 {PRESET_ROW_WIDTH-32} 1','No','Show','Always')]
        c.define(key,kids,[ui.action('Mouse Down','Toggle Switch',f'Parameter {select}'),
                           *bank_and_toggle('Double Click',f'Parameter {load}'),
                           *bank_and_toggle('Enter Pressed',confirm)])
        nodes.append(ui.entry(key,key,ui.obj(('version',1),('handleName','Data')),
                              f'0 {y} {PRESET_ROW_WIDTH} {PRESET_ROW_HEIGHT}','Yes','Hide','Always',
                              remap=[('Data',cursor_handle)],
                              invalidating=[f'NonZero/{row_handle}',list_gate]))
        c.slots.append(dict(index=select,x=24,y=150+y,w=PRESET_ROW_WIDTH,h=PRESET_ROW_HEIGHT,style='browser'))
    scroll_gates=[list_gate,
                  f'RangedEnabling/{PRESET_LIST_ROWS+1}/{count_steps-1}/{count_steps}/{count_handle}']
    nodes.append(list_scrollbar('Preset scrollbar',b['browser.scroll'],gates=scroll_gates))
    c.slots.append(dict(index=b['browser.scroll'],x=24+PRESET_SCROLL_X,y=150+PRESET_LIST_TOP,
                        w=PRESET_SCROLL_WIDTH,h=PRESET_SCROLL_HEIGHT,style='browser'))
    hint=c.label('Preset scroll instructions',PRESET_SCROLL_HINT,
                 '16 396 500 34',15,'ffb8bac0',align='left verticallyCentred')
    result_gates=[list_gate,f'NonZero/{count_handle}']
    for gate in result_gates:when(hint,gate,ui)
    nodes.append(hint)
    x,y,w,h=PRESET_SELECT_BOUNDS
    select_button=entry(cursor,'PresetSelect',[
        c.label('caption',PRESET_SELECT_CAPTION,f'0 0 {w} {h}',22,'fff4f3ef',align='horizontallyCentred verticallyCentred')],
        f'{x} {y} {w} {h}',[*bank_and_toggle('Mouse Down',confirm),*bank_and_toggle('Enter Pressed',confirm)],background='ff303239')
    for gate in result_gates:when(select_button,gate,ui)
    nodes.append(select_button)
    empty=c.label('No search matches','No matching presets','0 110 1232 120',23,'ffb8bac0',
                  align='horizontallyCentred verticallyCentred')
    for gate in (list_gate,f'IndexedEnabling/0/{count_steps}/{count_handle}'):
        when(empty,gate,ui)
    nodes.append(empty)
    nodes.append(ui.entry('Browser preset count','Label',
                          ui.label_data('Value','ffb8bac0',18,'horizontallyCentred verticallyCentred'),
                          '516 396 200 34','No','Show','Always',remap=[('Data',count_handle)]))

    done=entry(b['ui.presets.searchOpen'],'PresetSearchDone',[
        c.label('caption','DONE','0 0 246 60',24,'fff4f3ef',align='horizontallyCentred verticallyCentred')],
        KEYBOARD_FOOTER_BOUNDS['Done'],toggle('Data'),background='ff303239')
    c.define('PresetSearchKeyboard',keyboard_keys(c,search_command,'PresetKeyCaptions','Search',
             'Local/2/presetSearchSymbols')+[done],[])
    nodes.append(ui.entry('Preset search keyboard','PresetSearchKeyboard',
                          ui.obj(('version',1),('handleName','Data')),'0 0 1232 390',
                          'Children','Show','Always',invalidating=[keyboard_gate]))

    category_focus=f"Parameter {b['visual.browserCategoryCursorRow']}"
    category_select=f"Parameter {b['ui.presets.categorySelect']}"
    category_nodes=[c.label('Category picker title',PRESET_CATEGORY_HEADER,'16 4 840 48',27,'fff4f3ef')]
    c.define('PresetCategoryCursor',[],[],background='ff9a9ca3',ignore_mouse=True)
    for row in range(PRESET_LIST_ROWS):
        key=f'PresetCategoryRow{row}'
        row_handle=f"Parameter {b[f'visual.browserCategoryRow.{row}']}"
        checked=f"Parameter {b[f'visual.browserCategoryChecked.{row}']}"
        row_y=PRESET_LIST_TOP+PRESET_ROW_HEIGHT*row
        row_bounds=f'0 0 {PRESET_ROW_WIDTH} {PRESET_ROW_HEIGHT}'
        selection=ui.obj(('version',2),('imageType','FilmStrip'),('colour','0'),
                         ('image',PRESET_CATEGORY_SELECTION_FACE),('numFrames',2),('handleName',checked))
        c.define(key,[
            ui.entry('Category selection','Image',selection,row_bounds,'No','Show','Always'),
            ui.entry('Category cursor marker','PresetCategoryCursor',ui.obj(('version',1),('handleName','Data')),
                     '5 9 3 26','No','Hide','Always',
                     invalidating=[f'IndexedEnabling/{row+1}/{PRESET_LIST_ROWS+1}/{category_focus}']),
            ui.entry('Category name','Label',ui.label_data('Value','fff4f3ef',23,'left verticallyCentred'),
                     '16 0 940 44','No','Show','Always',remap=[('Data',row_handle)]),
            ui.entry('Category divider','Separator',
                     ui.obj(('version',1),('colour','ff303236'),('separatorType',1)),
                     f'16 44 {PRESET_ROW_WIDTH-32} 1','No','Show','Always'),
            ui.entry('Toggle category row','Button',
                     ui.button_data(PRESET_ROW_TOUCH_FACE,PRESET_ROW_TOUCH_FACE,row+1,PRESET_LIST_ROWS+1),
                     row_bounds,'No','Hide','Always',remap=[('Data',category_select)]),
        ],[ui.action('Enter Pressed','Toggle Switch',category_confirm)])
        category_nodes.append(ui.entry(key,key,ui.obj(('version',1),('handleName','Data')),
                                       f'0 {row_y} {PRESET_ROW_WIDTH} {PRESET_ROW_HEIGHT}',
                                       'Yes','Hide','Always',remap=[('Data',category_cursor_handle)],
                                       invalidating=[f'NonZero/{row_handle}']))
    category_nodes.append(list_scrollbar('Category scrollbar',b['ui.presets.categoryScroll']))
    category_nodes.append(c.label('Category scroll instructions',PRESET_CATEGORY_HINT,
                                  '16 396 830 34',15,'ffb8bac0'))
    category_nodes.append(entry(category_cursor,'PresetCategoriesDone',[
        c.label('caption',PRESET_CATEGORY_DONE,f'0 0 {w} {h}',22,'fff4f3ef',
                align='horizontallyCentred verticallyCentred')],
        f'{x} {y} {w} {h}',toggle(categories_open),background='ff303239'))
    c.define('PresetCategoriesPicker',category_nodes,[],background='ff141517')
    c.define('PresetListPanel',nodes,[],background='ff141517')
    height=470 if c.page.get('main_overview') else 438
    overlay_bounds=f'24 150 1232 {height}'
    c.children.append(ui.entry('Preset dropdown','PresetListPanel',ui.obj(('version',1),('handleName','Data')),
                               overlay_bounds,'Children','Hide','Always',
                               remap=[('Data',open_handle)],invalidating=['IndexedEnabling/1/2/'+open_handle,
                                                                       categories_closed]))
    c.children.append(ui.entry('Preset categories picker','PresetCategoriesPicker',
                               ui.obj(('version',1),('handleName','Data')),overlay_bounds,
                               'Children','Hide','Always',remap=[('Data',categories_open)],
                               invalidating=['IndexedEnabling/1/2/'+categories_open]))


def assets(out,font):
    selected_rows=Image.new('RGBA',(PRESET_ROW_WIDTH,2*PRESET_ROW_HEIGHT))
    rows_draw=ImageDraw.Draw(selected_rows)
    rows_draw.rectangle((0,PRESET_ROW_HEIGHT,PRESET_ROW_WIDTH-1,2*PRESET_ROW_HEIGHT-3),fill='#48361f')
    rows_draw.text((PRESET_ROW_WIDTH-16,PRESET_ROW_HEIGHT+22),'Selected',font=font(18,True),
                   fill=PRESET_FAVORITE_TINT,anchor='rm')
    selected_rows.save(out/PRESET_CATEGORY_SELECTION_FACE,optimize=True)
    # Draw the icon into the native touch background so it paints with the field.
    search_box=Image.new('RGBA',(1232,48))
    ImageDraw.Draw(search_box).rounded_rectangle((0,0,1231,47),radius=6,fill=PANEL,outline='#747882')
    search_icon=Image.new('RGBA',(104,104))
    draw=ImageDraw.Draw(search_icon)
    draw.line((61,61,88,88),fill=WHITE,width=11)
    draw.ellipse((83,83,93,93),fill=WHITE)
    draw.ellipse((8,8,71,71),outline=WHITE,width=10)
    search_box.alpha_composite(search_icon.resize((26,26),Image.Resampling.LANCZOS),(16,11))
    search_box.save(out/PRESET_SEARCH_FACE,optimize=True)
    thumb=Image.new('RGBA',(30,56))
    thumb_draw=ImageDraw.Draw(thumb)
    thumb_draw.rounded_rectangle((1,1,28,54),radius=8,fill='#aeb0b7',outline='#d6d8dd',width=2)
    for y in (21,27,33):
        thumb_draw.rounded_rectangle((8,y,21,y+2),radius=1,fill='#44464c')
    thumb.save(out/'preset-scroll-thumb.png')
    # Its nearly transparent fill leaves the native row text and highlight visible.
    Image.new('RGBA',(PRESET_ROW_WIDTH,PRESET_ROW_HEIGHT),(0,0,0,1)).save(out/PRESET_ROW_TOUCH_FACE)
    key_sizes=(PRESET_KEY_SIZE,(PRESET_KEYBOARD_BACKSPACE[1],60))
    key_sizes+=tuple((width,60) for _,_,width in PRESET_KEYBOARD_FOOTER)
    for size in key_sizes:
        button_art(size,False).save(out/f'preset-key-{size[0]}-{size[1]}.png')
    for _,command,_,direction in PRESET_STEPPERS:
        face=theme.dropdown_art((56,56))
        preset_step_arrow(ImageDraw.Draw(face),28,28,direction)
        face.save(out/f'preset-step-{command}.png')
    points=[]
    for point in range(10):
        angle=point*pi/5-pi/2
        radius=49 if point%2==0 else 23
        points.append((round(84+radius*cos(angle)),round(84+radius*sin(angle))))
    for selected in (False,True):
        face=theme.dropdown_art((56,56))
        star=Image.new('RGBA',(168,168))
        draw=ImageDraw.Draw(star)
        if selected:draw.polygon(points,fill=PRESET_FAVORITE_TINT)
        else:draw.line([*points,points[0]],fill=WHITE,width=7,joint='curve')
        face.alpha_composite(star.resize(face.size,Image.Resampling.LANCZOS))
        face.save(out/preset_favorite_face(selected))
    strip=Image.new('RGBA',(100,48*127))
    for frame in range(127):
        # Keep the readout above this small slider unobscured. Its metal rail
        # and cap use the same renderer as every larger horizontal fader.
        tile=Image.new('RGBA',(100,48))
        tile.alpha_composite(theme.fader(100,frame).resize((100,24),Image.Resampling.LANCZOS),(0,24))
        strip.paste(tile,(0,frame*48))
    strip.save(out/'chip-fader.png')
    for on in (False,True):
        switch=Image.new('RGBA',(100,48));draw=ImageDraw.Draw(switch)
        draw.rounded_rectangle((18,11,81,36),radius=13,fill=RED if on else '#222428',
                               outline='#ff5368' if on else '#656872')
        thumb_x=59 if on else 21
        draw.ellipse((thumb_x,14,thumb_x+19,33),fill=WHITE if on else MUTED)
        switch.save(out/(FX_SWITCH_ON if on else FX_SWITCH_OFF))
        im=theme.switch_art((100,48),on);d=ImageDraw.Draw(im)
        d.text((50,24),'ON' if on else 'OFF',font=font(16,True),fill=WHITE,anchor='mm');im.save(out/f'chip-{"on" if on else "off"}.png')
        for step in range(32):
            im=theme.switch_art((72,48),on);d=ImageDraw.Draw(im)
            d.text((36,24),f'{step+1:02d}',font=font(20,True),fill=WHITE if on else MUTED,anchor='mm');im.save(out/f'step-{step+1:02d}-{"on" if on else "off"}.png')
        strip=Image.new('RGBA',(72,112*128))
        for frame in range(128):
            d=ImageDraw.Draw(strip);y=frame*112
            d.rounded_rectangle((0,y,71,y+111),radius=4,fill='#18191d',outline=EDGE)
            height=round(frame/127*100)
            for gy in (27,55,83):d.line((4,y+gy,67,y+gy),fill='#2d2f31')
            if height:
                bar=theme.gradient((52,height),'#ff344c' if on else '#74777a','#b30024' if on else '#3a3d40').convert('RGBA')
                strip.paste(bar,(10,y+106-height))
        strip.save(out/f'step-velocity-{"on" if on else "off"}.png')


def build(c):
    ui=c.ui;byid=c.byid;page=c.page;kind=page['kind'];d=c.draw
    def add(index,x,y,w,h,style):
        c.slots.append(dict(index=index,x=x,y=y,w=w,h=h,style=style))
    def mapq(q,index):c.mapping[f'Q-Link {q}']=index
    def custom(index,name,kids,bounds,actions,*,define_here=True):
        key=f'Extra-{name}-{index}'
        if define_here:c.define(key,kids,actions)
        c.children.append(ui.entry(name,key,ui.obj(('version',1),('handleName','Data')),bounds,'Yes','Hide','Always',remap=[('Data',f'Parameter {index}')]))
    if kind=='lfopanels':
        for channel in range(2):
            x=24+628*channel;d.rounded_rectangle((x,88,x+604,584),radius=8,fill=PANEL,outline=EDGE)
            shape=byid[f'ui.lfo{channel}.waveform'];rate=byid[f'lfo{channel}.rateHz'];sync=byid[f'lfo{channel}.tempoSync'];cycle=byid[f'lfo{channel}.beatsPerCycle']
            custom(shape,'LFO shape',[c.label('name',f'LFO {channel+1}   >','8 0 170 44',21,'fff4f3ef'),c.label('value',None,'192 0 380 44',21,'fff4f3ef','Value')],f'{x+6} 92 592 48',[ui.action('Mouse Down','Show Overlay','Data','menu overlay')])
            add(shape,x+6,92,592,48,'mode');mapq(13+channel,shape)
            d.rounded_rectangle((x+12,140,x+592,336),radius=4,fill='#18191d')
            d.rounded_rectangle((x+6,92,x+598,140),radius=4,fill='#18191d')
            d.line((x+14,238,x+590,238),fill='#383a3b')
            for point in range(96):c.children.extend(c.line_segment(f'LFO {channel+1} line {point}','lfo-line.png',x+14+point*6,142,6,192,'lfo',channel,point))
            c.children.append(c.graph_shield(f'LFO {channel+1} readonly graph',f'{x+13} 142 577 192'))
            for col,(index,caption,q) in enumerate(((rate,'RATE',9),(sync,'TEMPO SYNC',5),
                                                   (cycle,'BEATS PER CYCLE',1))):
                xx=x+12+196*col
                c.children.append(c.control(index,xx,382,188,124,'sourceRow',caption,flat_readout=True))
                add(index,xx,382,188,124,'sourceRow')
                c.slots[-1]['caption']=caption
                mapq(q+channel,index)
            c.rects.append(f'{x-4} 84 612 430')
        return True
    if kind in ('effectpanels','effectbank'):
        native_groups=page.get('fx_groups')
        if native_groups:
            titles=native_groups
        else:
            legacy_groups=FX_STAGES[page['fx_stage']] if kind=='effectpanels' else [FX_FILTER_BANK]
            titles=[title for title,_ in legacy_groups]
        serial=0;effect_definitions=set()
        for group,title in enumerate(titles):
            panel_width=(604 if len(titles)==2 else 1232) if native_groups else (400 if kind=='effectpanels' else 1232)
            gap=24 if native_groups else 16
            x=24+(panel_width+gap)*group
            d.rounded_rectangle((x,88,x+panel_width,608 if native_groups else 584),
                                radius=8,fill=PANEL,outline=EDGE)
            selector,cases=mpc_effects.panel_cases(title,separate=bool(native_groups))
            if native_groups:
                heading_font=c.font(21,True)
                d.text((x+14,116),title,font=heading_font,fill=WHITE,anchor='lm')
                enabled=cases[0][0]
                index=byid['effects.'+enabled]
                switch_x=x+14+int(heading_font.getlength(title))+18
                button=ui.entry('toggle','Button',ui.button_data(FX_SWITCH_ON,FX_SWITCH_OFF,1,1),
                                '0 0 100 48','No','Show','Always')
                custom(index,title+' On',[button],f'{switch_x} 92 100 48',[
                    ui.action('Mouse Down','Q-Link','Data'),ui.action('Enter Pressed','Toggle Switch','Data')])
                add(index,switch_x,92,100,48,'fxswitch')
                mapq(1 if title=='EQ' else 9+group,index)
            elif title=='DISTORTION & ANALOG COLORATION':
                d.text((x+12,98),'DISTORTION &',font=c.font(12,True),fill=WHITE)
                d.text((x+12,115),'ANALOG COLORATION',font=c.font(12,True),fill=WHITE)
            else:d.text((x+12,104),title,font=c.font(19,True),fill=WHITE)
            divider=148 if native_groups else 142
            d.line((x+12,divider,x+panel_width-12,divider),fill='#5b5d5f')
            if selector:
                index=byid['effects.'+selector]
                inset,y,height=(max(panel_width-240,switch_x-x+112),92,48) if native_groups else (160,91,48)
                xx=x+inset;width=panel_width-inset-12
                d.rounded_rectangle((xx,y+3,xx+width,y+height-3),radius=5,fill='#18191d',outline=EDGE)
                options=c.params[index].get('menuChoices',c.params[index].get('choices',[]))
                size=min(17,max(12,int((width-30)/max(map(len,options))/.6)))
                kids=[c.label('value',None,f'8 0 {width-34} {height}',size,'fff4f3ef','Value',align='horizontallyCentred verticallyCentred'),c.label('arrow','v',f'{width-25} 0 20 {height}',16,'fff4f3ef')]
                bounds=f'{xx} {y} {width} {height}'
                name=title+' type' if native_groups else 'Effect type'
                custom(index,name,kids,bounds,[ui.action('Mouse Down','Show Overlay','Data','menu overlay'),ui.action('Enter Pressed','Show Overlay','Data','menu overlay')])
                add(index,xx,y,width,height,'fxheader');c.slots[-1]['value_size']=size
                mapq(13+group,index)
                c.rects.append(bounds)
            elif not native_groups:d.text((x+panel_width-18,112),'3-BAND',font=c.font(16),fill=MUTED,anchor='rm')
            columns=3 if native_groups or title in ('CHORUS','FILTER BANK') else 2
            cell_width=(panel_width-16)//columns
            positions={}
            for state,items in cases.items():
                for position,item in enumerate(items[1:] if native_groups else items):
                    for key in item if isinstance(item,tuple) else [item]:
                        positions.setdefault((position,key),[]).append(state)
            for (i,key),states in positions.items():
                index=byid['effects.'+key];p=c.params[index]
                row,col=divmod(i,columns)
                if native_groups and title=='EQ':
                    col,row=((0,0),(0,1),(1,0),(1,1),(1,2),(2,0),(2,1))[i]
                cell=cell_width-10 if native_groups else cell_width
                height=106 if native_groups else 72
                xx=x+(13 if native_groups else 8)+col*cell_width
                yy=(160 if native_groups else 150)+row*height
                caption=fx_caption(key);options=p.get('menuChoices',p.get('choices',[]))
                if native_groups:
                    for prefix in ('FILTER BANK ','PHASER ','CHARACTER '):
                        caption=caption.removeprefix(prefix)
                size=min(16,max(10,int((cell-16)/max(1,max(map(len,options),default=1))/.6)))
                # The three-column chorus field must fit Random Glide beside its arrow.
                if key=='chorusWaveform' and not native_groups:
                    size=min(size,12)
                kids=[c.label('name',caption,f'0 0 {cell} {22 if native_groups else 15}',
                              16 if native_groups else 11,'ffb8bac0',align='horizontallyCentred verticallyCentred')]
                choice=effect_control_uses_menu(p)
                if p['kind']=='bool':kids.append(ui.entry('toggle','Button',ui.button_data('chip-on.png','chip-off.png',1,1),f'{(cell-100)//2} {30 if native_groups else 20} 100 48','Yes','Show','Always'))
                elif choice:
                    top=22 if native_groups else 20
                    choice_height=height-top if native_groups else 48
                    kids.extend([c.label('value',None,f'4 {top} {cell-25} {choice_height}',size,'fff4f3ef','Value',align='horizontallyCentred verticallyCentred'),c.label('arrow','v',f'{cell-20} {top} 16 {choice_height}',12,'fff4f3ef')])
                else:
                    diameter,knob_y,value_y,value_h=(58,22,82,24) if native_groups else (48,13,58,14)
                    strip=f'knob-{64 if native_groups else 48}-{"bi" if p["min"]<0 else "uni"}.png'
                    kids.extend([ui.entry('knob','Knob',ui.knob_filmstrip_data(strip,127),
                                          f'{(cell-diameter)//2} {knob_y} {diameter} {diameter}','No','Show','Always'),
                                 c.label('value',None,f'0 {value_y} {cell} {value_h}',16 if native_groups else 11,
                                         'fff4f3ef','Value',align='horizontallyCentred verticallyCentred',
                                         unit=p['unit'],value_parameter=index if native_groups else None)])
                conditions=([(selector,states,len(cases))] if selector else [])+mpc_effects.field_gates(key)
                # Reuse one widget for contiguous mode ranges. Separate
                # widgets are needed only for disjoint alternatives.
                choices=[[(gate,allowed,count) for allowed in mpc_effects.mode_ranges(values)]
                         for gate,values,count in conditions if len(set(values))<count]
                for gates in product(*choices):
                    actions=[ui.action('Mouse Down','Show Overlay','Data','menu overlay')] if choice else ui.control_actions('knob bipolar' if p['min']<0 else 'knob overlay')
                    definition=f'EffectControl-{index}-{cell}'
                    if definition not in effect_definitions:
                        c.define(definition,kids,actions);effect_definitions.add(definition)
                    c.children.append(ui.entry(f'Effect control {serial}',definition,ui.obj(('version',1),('handleName','Data')),f'{xx} {yy} {cell} {height}','Yes','Hide','Always',remap=[('Data',f'Parameter {index}')]))
                    serial+=1
                    for gate,values,count in gates:when(c.children[-1],mpc_effects.visibility_handle(gate,values,count,byid),ui)
                    add(index,xx,yy,cell,height,'fxmini');c.slots[-1].update(caption=caption,value_size=size,fx_conditions=list(gates))
                if native_groups and title=='EQ':
                    mapq(2+i,index)
                elif native_groups and key=='phaserStages':
                    mapq(13+group,index)
                elif not native_groups and not selector and i<3:
                    mapq(1+i,index);c.rects.append(f'{xx} {yy} {cell} 72')
        return True
    if kind=='arpgrid':
        start,stop=page.get('arp_steps',(0,32))
        banked='arp_steps' in page
        for n,index in enumerate(page['params'][:len(ARP_SETTINGS)]):
            p=c.params[index];x=28+122*n;y=90;caption=theme.title(p).replace('ARP ','').upper()
            kids=[c.label('name',caption,'4 0 104 20',12)]
            if p['kind']=='choice' or p.get('menuChoices'):
                size=15 if p['id']=='arpeggiator.mode' else 17
                kids.extend([c.label('value',None,'4 24 90 40',size,'fff4f3ef','Value'),c.label('arrow','v','94 24 18 40',16,'fff4f3ef')])
            elif p['kind']=='bool':kids.append(ui.entry('toggle','Button',ui.button_data('chip-on.png','chip-off.png',1,1),'6 22 100 48','Yes','Show','Always'))
            else:kids.extend([c.label('value',None,'4 20 104 24',15,'fff4f3ef','Value',unit=p['unit']),ui.entry('fader','Knob',ui.knob_filmstrip_data('chip-fader.png',127,'Horizontal'),'6 22 100 48','No','Show','Always')])
            overlay='menu overlay' if p['kind']=='choice' else 'knob overlay'
            actions=[ui.action('Mouse Down','Show Overlay','Data','menu overlay')] if p['kind']=='choice' or p.get('menuChoices') else ui.control_actions(overlay)
            custom(index,'Arp setting',kids,f'{x} {y} 112 72',actions,define_here=start==0)
            add(index,x,y,112,72,'chip');mapq(13+n%4-4*(n//4),index)
            d.rounded_rectangle((x-2,y-2,x+114,y+74),radius=5,fill=PANEL,outline=EDGE)
        if banked:
            hint=f'STEPS {start+1}-{stop}   /   TAP A STEP: ON/OFF   /   DRAG RIGHT: LENGTH   /   DRAG UP: VELOCITY'
        else:
            for group_start in range(0,len(ARP_SETTINGS),4):
                count=min(4,len(ARP_SETTINGS)-group_start)
                c.rects.append(f'{24+122*group_start} 86 {122*(count-1)+120} 80')
            hint='32 USER STEPS   /   TAP NUMBER: ON/OFF   /   DRAG RIGHT: LONGER   /   DRAG UP: LOUDER'
        d.text((1020,126),'TEMPO: HOST',font=c.font(16),fill=MUTED,anchor='lm')
        d.text((28,180),hint,font=c.font(14),fill=MUTED)
        editor='ArpStepEditor'
        if start==0:
            height=256 if banked else 112
            axes=ui.obj(('version',1),('xPositionHandle','StepLength'),
                        ('yPositionHandle','StepVelocity' if banked else 'Data'),('image','puck-red.png'))
            readout=ui.label_data('Value','ffb8bac0',15 if banked else 18,'horizontallyCentred verticallyCentred')
            readout=ui.Obj([(key,'WithPrefix[L ]/StepLength' if key=='handleName' else value) for key,value in readout])
            actions=[ui.action('Mouse Down','Q-Link','Data')] if banked else []
            children=[ui.entry('Step length velocity','XYPad',axes,f'0 0 72 {height}','No','Show','Always'),
                      ui.entry('Step length readout','Label',readout,f'0 {height} {36 if banked else 72} 18','No','Show','Always')]
            if banked:
                value=ui.label_data('Value','fff4f3ef',17,'horizontallyCentred verticallyCentred')
                children.append(ui.entry('Step velocity readout','Label',value,f'36 {height} 36 18','No','Show','Always'))
            c.define(editor,children,actions)
        for step,x,y,height in arp_step_geometry(page):
            enabled=byid[f'arpStep{step}.enabled'];length=byid[f'arpStep{step}.length'];velocity=byid[f'arpStep{step}.velocity']
            c.children.append(ui.entry(f'Step {step+1} enabled','Button',ui.button_data(f'step-{step+1:02d}-on.png',f'step-{step+1:02d}-off.png',1,1),f'{x} {y} 72 48','Yes','Show','Always',remap=[('Data',f'Parameter {enabled}')]))
            add(enabled,x,y,72,48,'step.enabled')
            # Native ColourBar visibility uses a concrete handle on the tab.
            for state in (0,1):
                image=f'step-velocity-{"on" if state else "off"}.png'
                display=ui.obj(('version',2),('imageType','FilmStrip'),('colour','0'),('image',image),
                               ('numFrames',128),('handleName',f'Parameter {velocity}'))
                c.children.append(ui.entry(f'Step {step+1} velocity display {state}','Image',display,
                    f'{x} {y+48} 72 {height}','No','Hide','Always',invalidating=[f'IndexedEnabling/{state}/2/Parameter {enabled}']))
            focus_target=byid[f'ui.arp.velocity.{step}'] if banked else velocity
            remap=[('Data',f'Parameter {focus_target}'),('StepLength',f'Parameter {length}')]
            if banked:remap.append(('StepVelocity',f'Parameter {velocity}'))
            c.children.append(ui.entry(f'Step {step+1} editor',editor,ui.obj(('version',1),('handleName','Data')),
                f'{x} {y+48} 72 {height+18}','Yes' if banked else 'No','Show','Always',remap=remap))
            add(length,x,y+48,72,height,'step.length');add(velocity,x,y+48,72,height,'step.velocity')
        if banked:
            for row in range(4):
                x=26+304*row
                c.rects.append(f'{x} 206 304 {48+height+22}')
                first=1+4*row
                d.text((x+152,552),f'VELOCITY  /  Q-LINKS {first}-{first+3}',
                       font=c.font(14),fill=MUTED,anchor='mm')
        return True
    return False


def render(c):
    page=c.page;d=c.draw;params=c.params;byid=c.byid;paste=c.paste;im=c.image
    if page['kind']=='legacyPerformance':
        d.text((38,90),'CATEGORY',font=c.font(12),fill=MUTED);d.text((38,112),c.value(params[byid['browser.category']]),font=c.font(22),fill=WHITE);d.text((274,112),'v',font=c.font(19),fill=WHITE)
    if page['kind']=='lfopanels':
        for channel in range(2):
            x=24+628*channel;d.text((x+14,98),f'LFO {channel+1}  >',font=c.font(21),fill=WHITE);d.text((x+200,98),c.value(params[byid[f'ui.lfo{channel}.waveform']]),font=c.font(21),fill=WHITE)
            for point in range(96):c.line_preview(im,'lfo-line.png',x+14+point*6,142,192,'lfo',channel,point)
    for slot in page['slots']:
        p=params[slot['index']];x=slot['x'];y=slot['y'];w=slot['w'];style=slot['style']
        native_fx=page.get('fx_groups')
        if style=='fxheader':
            if native_fx:continue  # The dropdown renderer draws the exact native labels.
            middle=y+slot['h']/2
            d.text((x+(w-26)/2,middle),c.value(p),font=c.font(slot['value_size']),fill=WHITE,anchor='mm')
            d.text((x+w-15,middle),'v',font=c.font(16),fill=WHITE,anchor='mm')
        elif style=='fxswitch':
            paste(im,FX_SWITCH_ON if p['default'] else FX_SWITCH_OFF,x,y)
        elif style=='fxmini':
            if not mpc_effects.visible(slot,params,byid):continue
            choice=effect_control_uses_menu(p)
            if native_fx and choice and p['kind']!='bool':continue
            caption_font=c.font(16 if native_fx else 11)
            d.text((x+w/2,y+(11 if native_fx else 7)),slot['caption'],font=caption_font,fill=MUTED,anchor='mm')
            if p['kind']=='bool':paste(im,'chip-on.png' if p['default'] else 'chip-off.png',x+(w-100)//2,y+(30 if native_fx else 20))
            elif choice:
                d.text((x+(w-20)/2,y+44),c.value(p),font=c.font(slot['value_size']),fill=WHITE,anchor='mm');d.text((x+w-12,y+44),'v',font=c.font(12),fill=WHITE,anchor='mm')
            else:
                diameter=64 if native_fx else 48
                strip=f'knob-{diameter}-{"bi" if p["min"]<0 else "uni"}.png'
                paste(im,strip,x+(w-diameter)//2,y+(20 if native_fx else 13),c.norm(p))
                d.text((x+w/2,y+(94 if native_fx else 66)),c.value(p),font=caption_font,fill=WHITE,anchor='mm')
        elif style=='chip':
            d.text((x+4,y),theme.title(p).replace('ARP ','').upper(),font=c.font(12),fill=MUTED)
            if p['kind']=='choice' or p.get('menuChoices'):d.text((x+4,y+28),c.value(p),font=c.font(17),fill=WHITE);d.text((x+96,y+28),'v',font=c.font(16),fill=WHITE)
            elif p['kind']=='bool':paste(im,'chip-on.png' if p['default'] else 'chip-off.png',x+6,y+22)
            else:d.text((x+4,y+20),c.value(p),font=c.font(15),fill=WHITE);paste(im,'chip-fader.png',x+6,y+22,c.norm(p),48)
    if page['kind']=='arpgrid':
        for step,x,y,height in arp_step_geometry(page):
            on=params[byid[f'arpStep{step}.enabled']]['default']>=.5
            length=params[byid[f'arpStep{step}.length']];velocity=params[byid[f'arpStep{step}.velocity']]
            state='on' if on else 'off'
            paste(im,f'step-{step+1:02d}-{state}.png',x,y)
            paste(im,f'step-velocity-{state}.png',x,y+48,c.norm(velocity),height,128)
            paste(im,'puck-red.png',x+round(c.norm(length)*48),y+48+round((1-c.norm(velocity))*(height-24)))
            banked='arp_steps' in page
            d.text((x+(18 if banked else 36),y+height+57),'L '+c.value(length),
                   font=c.font_exact(11) if banked else c.font(11),fill=MUTED,anchor='mm')
            if banked:d.text((x+54,y+height+57),c.value(velocity) if on else 'OFF',
                             font=c.font(11),fill=WHITE,anchor='mm')
