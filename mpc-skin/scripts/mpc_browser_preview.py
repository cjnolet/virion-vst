"""Render the preset browser and its category list."""
from PIL import Image,ImageDraw

from mpc_extra_panels import (PRESET_CATEGORY_DIVIDER_COLOUR, PRESET_CATEGORY_DIVIDER_HEIGHT,
                              PRESET_CATEGORY_DONE_BOUNDS, PRESET_CATEGORY_DONE_CAPTION,
                              PRESET_CATEGORY_HEADER, PRESET_CATEGORY_HINT,
                              PRESET_CATEGORY_SELECTION_FACE,
                              PRESET_FAVORITE_TINT, PRESET_HEADER_HEIGHT, PRESET_HEADER_TITLE_HEIGHT,
                              PRESET_HEADER_Y, PRESET_LIST_ROWS, PRESET_LIST_TOP,
                              PRESET_ROW_FAVORITE_FACE, PRESET_ROW_HEIGHT, PRESET_ROW_ORIGIN_RIGHT,
                              PRESET_ROW_STAR_SIZE, PRESET_ROW_STAR_X, PRESET_ROW_TITLE_WIDTH, PRESET_ROW_TITLE_X,
                              PRESET_ROW_WIDTH, PRESET_SCROLL_HEIGHT,
                              PRESET_SCROLL_HINT, PRESET_SCROLL_WIDTH, PRESET_SCROLL_X,
                              PRESET_SEARCH_FACE, PRESET_SEARCH_TEXT_X, PRESET_SELECT_BOUNDS,
                              PRESET_SELECT_CAPTION, PRESET_SELECTION_BACKGROUND)


def _category_trigger(draw,font,favorites,selected):
    label='Favorites' if favorites else (
        f'{len(selected)} selected' if len(selected)>1 else next(iter(selected),'All categories'))
    title_y=PRESET_HEADER_Y+PRESET_HEADER_TITLE_HEIGHT/2
    value_y=PRESET_HEADER_Y+(PRESET_HEADER_TITLE_HEIGHT+PRESET_HEADER_HEIGHT)/2
    draw.rounded_rectangle((24,PRESET_HEADER_Y,303,PRESET_HEADER_Y+PRESET_HEADER_HEIGHT-1),
                           radius=7,fill='#212225',outline='#393b40')
    draw.text((38,title_y),'CATEGORIES',font=font(20),fill='#b8bac0',anchor='lm')
    draw.text((38,value_y),label,font=font(23 if favorites else 28),
              fill=PRESET_FAVORITE_TINT if favorites else '#f4f3ef',anchor='lm')
    if favorites and selected:
        draw.text((148,value_y),'+ categories',font=font(18),fill='#f4f3ef',anchor='lm')
    draw.text((282,value_y),'v',font=font(20),fill='#f4f3ef',anchor='mm')


def _selected_categories(mask,choices):
    return [name for bit,name in enumerate(choices[1:]) if mask & (1<<bit)]


def render_category_trigger(c):
    favorites=c.params[c.byid['browser.favoritesFilter']]['default']>=.5
    mask=round(c.params[c.byid['browser.categories']]['default'])
    choices=c.params[c.byid['browser.category']]['choices']
    _category_trigger(c.draw,c.font,favorites,_selected_categories(mask,choices))


def _scrollbar(image,draw,skins,scroll):
    thumb=Image.open(skins/'preset-scroll-thumb.png').convert('RGBA')
    list_y=150+PRESET_LIST_TOP
    rail_x=24+PRESET_SCROLL_X+PRESET_SCROLL_WIDTH//2
    draw.rounded_rectangle((rail_x-4,list_y,rail_x+4,list_y+PRESET_SCROLL_HEIGHT-1),
                           radius=3,fill='#393b40')
    image.alpha_composite(thumb,(rail_x-thumb.width//2,
                                  list_y+round((PRESET_SCROLL_HEIGHT-thumb.height)*scroll)))


def _footer_button(draw,font,caption,bounds=PRESET_SELECT_BOUNDS):
    x,y,width,height=bounds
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
    choices=['All / Clear','Favorites',choices[1],*sorted(choices[2:],key=str.casefold)]
    _category_trigger(draw,font,favorites,selected)
    draw.rectangle((24,150,1255,619),fill='#141517')
    draw.text((40,178),PRESET_CATEGORY_HEADER,font=font(27),fill='#f4f3ef',anchor='lm')
    with Image.open(skins/PRESET_CATEGORY_SELECTION_FACE) as frames:
        selection=frames.crop((0,PRESET_ROW_HEIGHT,PRESET_ROW_WIDTH,2*PRESET_ROW_HEIGHT))
    for row,name in enumerate(choices[:PRESET_LIST_ROWS]):
        y=150+PRESET_LIST_TOP+PRESET_ROW_HEIGHT*row
        if name in selected or (name=='Favorites' and favorites) or (row==0 and not selected and not favorites):
            image.alpha_composite(selection,(24,y))
        if row==0:
            draw.rectangle((29,y+9,31,y+34),fill='#9a9ca3')
        draw.text((40,y+22),name,font=font(23),fill='#f4f3ef',anchor='lm')
        draw.line((40,y+44,24+PRESET_ROW_WIDTH-16,y+44),fill='#303236',width=1)
        if name=='User':
            bottom=y+PRESET_ROW_HEIGHT
            draw.rectangle((40,bottom-PRESET_CATEGORY_DIVIDER_HEIGHT,24+PRESET_ROW_WIDTH-17,bottom-1),
                           fill='#'+PRESET_CATEGORY_DIVIDER_COLOUR[2:])
    if len(choices)>PRESET_LIST_ROWS:
        _scrollbar(image,draw,skins,0)
    draw.text((40,563),PRESET_CATEGORY_HINT,font=font(15),fill='#aeb0b7',anchor='lm')
    _footer_button(draw,font,PRESET_CATEGORY_DONE_CAPTION,PRESET_CATEGORY_DONE_BOUNDS)
    return _save_view(image,out,'categories')


def render(skins,out,params,actual,font):
    if 'program_names' not in actual or 'values' not in actual:
        return None
    byid={parameter['id']:index for index,parameter in enumerate(params)}
    values=actual['values']
    program_names=actual['program_names']
    program_categories=actual.get('program_categories',())
    program_users=actual.get('program_users',())
    program_favorites=actual.get('program_favorites',())
    size=PRESET_ROW_STAR_SIZE
    with Image.open(skins/PRESET_ROW_FAVORITE_FACE) as strip:
        star=strip.crop((0,size,size,2*size))
    count=round(values[byid['browser.count']])
    scroll=values[byid['browser.scroll']]
    selection=round(values[byid['visual.browserSelectionRow']])

    image=Image.open(out/'00-main-content.png').convert('RGBA')
    draw=ImageDraw.Draw(image)
    favorites=values[byid['browser.favoritesFilter']]>=.5
    mask=round(values[byid['browser.categories']])
    choices=params[byid['browser.category']]['choices']
    selected=_selected_categories(mask,choices)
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
            title_font=font(23)
            while title and draw.textlength(title,font=title_font)>PRESET_ROW_TITLE_WIDTH:
                title=title[:-2]+'…'
                if title=='…':break
            if program<len(program_favorites) and program_favorites[program]:
                image.alpha_composite(star,(list_x+PRESET_ROW_STAR_X,y+11))
            draw.text((list_x+PRESET_ROW_TITLE_X,y+22),title,font=title_font,fill='#f4f3ef',anchor='lm')
            origin='User' if program<len(program_users) and program_users[program] else 'Factory'
            draw.text((list_x+PRESET_ROW_ORIGIN_RIGHT,y+22),origin,font=font(20),fill='#aeb0b7',anchor='rm')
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
    if program_categories:
        tags={tag for category in program_categories for tag in category.split(' / ')}
        choices=[*choices[:3],*(name for name in choices[3:] if name in tags)]
    category_path=_category_list(image,draw,skins,out,font,choices,favorites,selected)
    return preset_path,category_path
