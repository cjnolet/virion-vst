"""Render the open preset browser from the preview probe's catalogue and values."""
from PIL import Image,ImageDraw

from mpc_extra_panels import (PRESET_FAVORITE_TINT, PRESET_LIST_ROWS, PRESET_LIST_TOP,
                              PRESET_ROW_HEIGHT, PRESET_ROW_WIDTH, PRESET_SCROLL_HEIGHT,
                              PRESET_SCROLL_HINT, PRESET_SCROLL_WIDTH, PRESET_SCROLL_X,
                              PRESET_SEARCH_FACE, PRESET_SEARCH_TEXT_X)


def render(skins,out,params,actual,font):
    if 'program_names' not in actual or 'values' not in actual:
        return None
    byid={parameter['id']:index for index,parameter in enumerate(params)}
    values=actual['values']
    program_names=actual['program_names']
    program_categories=actual.get('program_categories',())
    count=round(values[byid['browser.count']])
    scroll=values[byid['browser.scroll']]

    image=Image.open(out/'00-main-content.png').convert('RGBA')
    draw=ImageDraw.Draw(image)
    favorites=values[byid['browser.favoritesFilter']]>=.5
    mask=round(values[byid['browser.categories']])
    choices=params[byid['browser.category']]['choices']
    selected=[name for bit,name in enumerate(choices[1:]) if mask & (1<<bit)]
    category='Favorites' if favorites else (
        f'{len(selected)} selected' if len(selected)>1 else next(iter(selected),'All categories'))
    draw.rounded_rectangle((24,88,303,143),radius=7,fill='#212225',outline='#393b40')
    draw.text((38,98),'CATEGORIES',font=font(15),fill='#aeb0b7',anchor='lm')
    draw.text((38,125),category,font=font(24),fill=PRESET_FAVORITE_TINT if favorites else '#f4f3ef',anchor='lm')
    draw.text((278,125),'v',font=font(19),fill='#f4f3ef',anchor='mm')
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
            draw.text((40,y+22),title,font=font(21),fill='#f4f3ef',anchor='lm')
            if category:
                draw.text((list_x+PRESET_ROW_WIDTH-16,y+22),category,font=font(18),fill='#aeb0b7',anchor='rm')
            draw.line((40,y+44,list_x+PRESET_ROW_WIDTH-16,y+44),fill='#303236',width=1)
    if count>PRESET_LIST_ROWS:
        thumb=Image.open(skins/'preset-scroll-thumb.png').convert('RGBA')
        rail_x=list_x+PRESET_SCROLL_X+PRESET_SCROLL_WIDTH//2
        draw.rounded_rectangle((rail_x-4,list_y,rail_x+4,list_y+PRESET_SCROLL_HEIGHT-1),
                               radius=3,fill='#393b40')
        image.alpha_composite(thumb,(rail_x-thumb.width//2,
                                     list_y+round((PRESET_SCROLL_HEIGHT-thumb.height)*scroll)))
        draw.text((rail_x,559),PRESET_SCROLL_HINT,font=font(15),fill='#aeb0b7',anchor='mm')
    if count==0:
        draw.text((640,320),'No matching presets',font=font(23),fill='#aeb0b7',anchor='mm')
    draw.text((640,559),actual['browser_count'],font=font(18),fill='#aeb0b7',anchor='mm')

    image.convert('RGB').save(out/'00-main-presets-content.png')
    screen=Image.open(out/'00-main-screen.png').convert('RGB')
    screen.paste(image.convert('RGB'),(0,110))
    screen.save(out/'00-main-presets-screen.png')
    return '00-main-presets-screen.png'
