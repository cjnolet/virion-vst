"""Render the preset browser and its category list."""
from PIL import Image,ImageDraw

from mpc_extra_panels import (PRESET_CATEGORY_DONE, PRESET_CATEGORY_HEADER, PRESET_CATEGORY_HINT,
                              PRESET_FAVORITE_TINT, PRESET_LIST_ROWS, PRESET_LIST_TOP,
                              PRESET_ROW_HEIGHT, PRESET_ROW_WIDTH, PRESET_SCROLL_HEIGHT,
                              PRESET_SCROLL_HINT, PRESET_SCROLL_WIDTH, PRESET_SCROLL_X,
                              PRESET_SEARCH_FACE, PRESET_SEARCH_TEXT_X, PRESET_SELECT_BOUNDS,
                              PRESET_SELECT_CAPTION, PRESET_SELECTION_BACKGROUND)


def _category_trigger(draw,font,favorites,selected):
    label='Favorites' if favorites else (
        f'{len(selected)} selected' if len(selected)>1 else next(iter(selected),'All categories'))
    draw.rounded_rectangle((24,88,303,143),radius=7,fill='#212225',outline='#393b40')
    draw.text((38,98),'CATEGORIES',font=font(15),fill='#aeb0b7',anchor='lm')
    draw.text((38,125),label,font=font(22 if favorites else 24),
              fill=PRESET_FAVORITE_TINT if favorites else '#f4f3ef',anchor='lm')
    if favorites and selected:
        draw.text((148,125),'+ categories',font=font(18),fill='#f4f3ef',anchor='lm')
    draw.text((278,125),'v',font=font(19),fill='#f4f3ef',anchor='mm')


def _scrollbar(image,draw,skins,scroll):
    thumb=Image.open(skins/'preset-scroll-thumb.png').convert('RGBA')
    list_y=150+PRESET_LIST_TOP
    rail_x=24+PRESET_SCROLL_X+PRESET_SCROLL_WIDTH//2
    draw.rounded_rectangle((rail_x-4,list_y,rail_x+4,list_y+PRESET_SCROLL_HEIGHT-1),
                           radius=3,fill='#393b40')
    image.alpha_composite(thumb,(rail_x-thumb.width//2,
                                  list_y+round((PRESET_SCROLL_HEIGHT-thumb.height)*scroll)))


def _footer_button(draw,font,caption):
    x,y,width,height=PRESET_SELECT_BOUNDS
    x+=24
    y+=150
    draw.rectangle((x,y,x+width-1,y+height-1),fill='#303239')
    draw.text((x+width//2,y+height//2),caption,font=font(22,True),fill='#f4f3ef',anchor='mm')


def _save_view(image,out,name):
    content=image.convert('RGB')
    content.save(out/f'00-main-{name}-content.png')
    screen=Image.open(out/'00-main-screen.png').convert('RGB')
    screen.paste(content,(0,110))
    path=f'00-main-{name}-screen.png'
    screen.save(out/path)
    return path


def _category_list(image,draw,skins,out,font,choices,favorites,selected):
    choices=['All / Clear','Favorites',*choices[1:3],*sorted(choices[3:],key=str.casefold)]
    if not favorites and not selected:
        # Show both a checked row and the wheel cursor in the stock preview.
        favorites=True
        selected=choices[4:5]
    _category_trigger(draw,font,favorites,selected)
    draw.rectangle((24,150,1255,619),fill='#141517')
    draw.text((40,178),PRESET_CATEGORY_HEADER,font=font(27),fill='#f4f3ef',anchor='lm')
    for row,name in enumerate(choices[:PRESET_LIST_ROWS]):
        y=150+PRESET_LIST_TOP+PRESET_ROW_HEIGHT*row
        if row==4:
            draw.rectangle((24,y,24+PRESET_ROW_WIDTH-1,y+PRESET_ROW_HEIGHT-1),fill=PRESET_SELECTION_BACKGROUND)
        draw.text((40,y+22),name,font=font(23),fill='#f4f3ef',anchor='lm')
        if name in selected or (name=='Favorites' and favorites):
            draw.text((24+PRESET_ROW_WIDTH-16,y+22),'Selected',font=font(18),
                      fill=PRESET_FAVORITE_TINT,anchor='rm')
        draw.line((40,y+44,24+PRESET_ROW_WIDTH-16,y+44),fill='#303236',width=1)
    _scrollbar(image,draw,skins,0)
    draw.text((40,563),PRESET_CATEGORY_HINT,font=font(15),fill='#aeb0b7',anchor='lm')
    _footer_button(draw,font,PRESET_CATEGORY_DONE)
    return _save_view(image,out,'categories')


def render(skins,out,params,actual,font):
    if 'program_names' not in actual or 'values' not in actual:
        return None
    byid={parameter['id']:index for index,parameter in enumerate(params)}
    values=actual['values']
    program_names=actual['program_names']
    program_categories=actual.get('program_categories',())
    count=round(values[byid['browser.count']])
    scroll=values[byid['browser.scroll']]
    selection=round(values[byid['visual.browserSelectionRow']])

    image=Image.open(out/'00-main-content.png').convert('RGBA')
    draw=ImageDraw.Draw(image)
    favorites=values[byid['browser.favoritesFilter']]>=.5
    mask=round(values[byid['browser.categories']])
    choices=params[byid['browser.category']]['choices']
    selected=[name for bit,name in enumerate(choices[1:]) if mask & (1<<bit)]
    _category_trigger(draw,font,favorites,selected)
    draw.rectangle((24,150,1255,619),fill='#141517')
    search_box=Image.open(skins/PRESET_SEARCH_FACE).convert('RGBA')
    image.alpha_composite(search_box,(24,154))
    draw.text((24+PRESET_SEARCH_TEXT_X,178),'Search presets...',font=font(26),fill='#f4f3ef',anchor='lm')
    draw.text((1236,178),'ABC',font=font(16),fill='#aeb0b7',anchor='rm')

    list_x,list_y=24,150+PRESET_LIST_TOP
    for row in range(PRESET_LIST_ROWS):
        program=round(values[byid[f'browser.row.{row}']])-1
        if 0<=program<len(program_names):
            category,separator,title=program_names[program].partition(' / ')
            title=title or program_names[program]
            if program<len(program_categories):
                category=program_categories[program]
            elif not separator or category=='Other':
                category=''
            y=list_y+PRESET_ROW_HEIGHT*row
            if row+1==selection:
                draw.rectangle((list_x,y,list_x+PRESET_ROW_WIDTH-1,y+PRESET_ROW_HEIGHT-1),
                               fill=PRESET_SELECTION_BACKGROUND)
            draw.text((40,y+22),title,font=font(21),fill='#f4f3ef',anchor='lm')
            if category:
                draw.text((list_x+PRESET_ROW_WIDTH-16,y+22),category,font=font(18),fill='#aeb0b7',anchor='rm')
            draw.line((40,y+44,list_x+PRESET_ROW_WIDTH-16,y+44),fill='#303236',width=1)
    if count>PRESET_LIST_ROWS:
        _scrollbar(image,draw,skins,scroll)
    if count:
        draw.text((40,563),PRESET_SCROLL_HINT,font=font(15),fill='#aeb0b7',anchor='lm')
        _footer_button(draw,font,PRESET_SELECT_CAPTION)
    else:
        draw.text((640,320),'No matching presets',font=font(23),fill='#aeb0b7',anchor='mm')
    draw.text((640,563),actual['browser_count'],font=font(18),fill='#aeb0b7',anchor='mm')

    preset_path=_save_view(image,out,'presets')
    category_path=_category_list(image,draw,skins,out,font,choices,favorites,selected)
    return preset_path,category_path
