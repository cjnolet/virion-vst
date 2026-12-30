"""Render the open preset browser from the preview probe's catalogue and values."""
from PIL import Image,ImageDraw


def render(skins,out,params,actual,font):
    if 'program_names' not in actual or 'values' not in actual:
        return None
    byid={parameter['id']:index for index,parameter in enumerate(params)}
    values=actual['values']
    program_names=actual['program_names']
    count=round(values[byid['browser.count']])
    scroll=values[byid['browser.scroll']]

    image=Image.open(out/'00-main-content.png').convert('RGBA')
    draw=ImageDraw.Draw(image)
    draw.rectangle((24,150,1255,619),fill='#141517')
    draw.rounded_rectangle((24,154,1255,202),radius=6,fill='#212225',outline='#747882')
    draw.text((40,178),'Search presets...',font=font(21),fill='#f4f3ef',anchor='lm')
    draw.text((1236,178),'ABC',font=font(16),fill='#aeb0b7',anchor='rm')

    cell=Image.open(skins/'browser-cell.png').convert('RGBA')
    for row in range(7):
        program=round(values[byid[f'browser.row.{row}']])-1
        if 0<=program<len(program_names):
            title=program_names[program].partition(' / ')[2] or program_names[program]
            y=214+46*row
            image.alpha_composite(cell,(24,y))
            draw.text((40,y+21),title,font=font(21),fill='#f4f3ef',anchor='lm')
    if count>7:
        thumb=Image.open(skins/'preset-scroll-thumb.png').convert('RGBA')
        draw.rounded_rectangle((1220,214,1228,532),radius=3,fill='#393b40')
        image.alpha_composite(thumb,(1224-thumb.width//2,214+round((318-thumb.height)*scroll)))
    if count==0:
        draw.text((640,320),'No matching presets',font=font(23),fill='#aeb0b7',anchor='mm')
    draw.text((640,559),actual['browser_count'],font=font(18),fill='#aeb0b7',anchor='mm')

    image.convert('RGB').save(out/'00-main-presets-content.png')
    screen=Image.open(out/'00-main-screen.png').convert('RGB')
    screen.paste(image.convert('RGB'),(0,110))
    screen.save(out/'00-main-presets-screen.png')
    return '00-main-presets-screen.png'
