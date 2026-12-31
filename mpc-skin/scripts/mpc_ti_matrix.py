"""The six TI modulation matrix slots."""

from mpc_extra_panels import EDGE, MUTED, PANEL, WHITE

ROW_TOP = 116
ROW_SPACING = 85
ROW_HEIGHT = 80
CELL_INSET = 4
CELL_HEIGHT = ROW_HEIGHT - 2 * CELL_INSET
SELECTOR_PADDING = 4
SOURCE_FONT = 23
DESTINATION_FONT = 22
AMOUNT_WIDTH = 70
AMOUNT_FONT = 28
AMOUNT_VALUE = (3, 7, AMOUNT_WIDTH - 6, 34)
AMOUNT_SLIDER = (3, 47, AMOUNT_WIDTH - 6, 18)
CENTER = 'horizontallyCentred verticallyCentred'


def rect_text(rect):
    return ' '.join(map(str, rect))


def selector_font(identity):
    return SOURCE_FONT if identity.endswith('.source') else DESTINATION_FONT


def build(c):
    if c.page['kind'] != 'tiMatrix':
        return False

    ui = c.ui
    def gate(index, enabled):
        return f'IndexedEnabling/{int(enabled)}/2/Parameter {index}'

    def matrix_link(row, field):
        indices='ui.matrix.qlink' if c.native_tabs else 'ui.qlink.'
        return c.byid[f'{indices}{(3-row)*4+field}'] if row<4 else None

    def selector(identity, rect, link=None):
        index = c.byid[identity]
        x, y, width, height = rect
        key = f'MatrixSelector{index}'
        actions = [ui.action('Mouse Down', 'Show Overlay', 'Data', 'menu overlay'),
                   ui.action('Enter Pressed', 'Show Overlay', 'Data', 'menu overlay')]
        if link is not None:
            actions.insert(0,ui.action('Mouse Down','Q-Link',f'Parameter {link}'))
        size = selector_font(identity)
        text_width = width - 2 * SELECTOR_PADDING
        text_bounds = (SELECTOR_PADDING, 0, text_width, height)
        c.define(key, [ui.entry('Selected option', 'Label',
                                ui.label_data('Value', 'fff4f3ef', size, 'left verticallyCentred'),
                                rect_text(text_bounds), 'No', 'Show', 'Always')], actions)
        available = c.byid[identity+'.available']
        place(identity, key, rect, index, [gate(available, True)])
        place(identity+' stored value', 'Label', (x+SELECTOR_PADDING,y,text_width,height),
              c.byid[identity+'.label'], [gate(available, False)], focus='No',
              data=ui.label_data('Value', 'ffaeb0b7', size, 'left verticallyCentred'))
        record(index, rect, 'modSelect')

    def place(name, kind, rect, index, conditions, *, focus='Yes', data=None, link=None):
        remap=[('Data',f'Parameter {index}')]
        if link is not None:
            remap.append(('DepthQLink',f'Parameter {link}'))
        c.children.append(ui.entry(name, kind, data or ui.obj(('version',1),('handleName','Data')),
                                   rect_text(rect), focus, 'Hide', 'Always',
                                   remap=remap, invalidating=conditions))

    def record(index, rect, style):
        x,y,w,h = rect
        c.slots.append(dict(index=index,x=x,y=y,w=w,h=h,style=style))

    c.define('MatrixDepth', [
        ui.entry('Depth slider','Slider',
                 ui.obj(('version',2),('sliderType','ColourBar'),('direction','Horizontal'),
                        ('backgroundColour','ff18191d'),('outlineColour','ff62666e'),
                        ('valueColour','ffed2443'),('isBipolar',True),('handleName','Data')),
                 rect_text(AMOUNT_SLIDER),'No','Show','Always'),
        ui.entry('Depth value','Label',ui.label_data('Value','fff4f3ef',AMOUNT_FONT,CENTER),
                 rect_text(AMOUNT_VALUE),'No','Show','Always')
    ], [ui.action('Mouse Down','Q-Link','DepthQLink'),*ui.control_actions('knob bipolar')[1:]])

    for link in range(16):
        c.mapping[f'Q-Link {link+1}']=c.byid[f'ui.matrix.qlink{link}']
    source_x, source_width = 52, 212
    destination_x, destination_spacing = 268, 330
    column_gap = 4
    destination_width = destination_spacing - AMOUNT_WIDTH - 2 * column_gap
    amount_offset = destination_width + column_gap
    heading_font = c.font(20,True)
    c.draw.text((source_x+SELECTOR_PADDING,97),'SOURCE',font=heading_font,fill=MUTED,anchor='lm')
    for leg in range(3):
        x=destination_x+destination_spacing*leg
        c.draw.text((x+SELECTOR_PADDING,97),f'DESTINATION {leg+1}',font=heading_font,fill=MUTED,anchor='lm')
        c.draw.text((x+amount_offset+AMOUNT_WIDTH-2,97),'AMOUNT',font=heading_font,fill=MUTED,anchor='rm')
    for row in range(6):
        top=ROW_TOP+ROW_SPACING*row
        y=top+CELL_INSET
        c.draw.rectangle((24,top,1256,top+ROW_HEIGHT-1),fill=PANEL)
        c.draw.text((38,top+ROW_HEIGHT/2),str(row+1),font=c.font(30,True),fill=WHITE,anchor='mm')
        prefix=f'ui.tiMatrix.{row}.'
        selector(prefix+'source', (source_x,y,source_width,CELL_HEIGHT), matrix_link(row,0))
        for leg in range(3):
            x=destination_x+destination_spacing*leg
            destination_rect=(x,y,destination_width,CELL_HEIGHT)
            amount_rect=(x+amount_offset,y,AMOUNT_WIDTH,CELL_HEIGHT)
            destination=prefix+f'dest{leg}'
            amount=prefix+f'amount{leg}'
            selector(destination,destination_rect)
            index=c.byid[amount]
            available=c.byid[destination+'.available']
            link=matrix_link(row,leg+1)
            place(amount,'MatrixDepth',amount_rect,index,[gate(available,True)],link=index if link is None else link)
            place(amount+' stored value','Label',amount_rect,index,[gate(available,False)],focus='No',
                  data=ui.label_data('Value','ffaeb0b7',AMOUNT_FONT,CENTER))
            record(index,amount_rect,'modDepth')
    return True


def render(c):
    for slot in c.page['slots']:
        x,y,w,h=(slot[field] for field in ('x','y','w','h'))
        parameter=c.params[slot['index']]
        value=c.value(parameter)
        if slot['style']=='modSelect':
            c.draw.text((x+SELECTOR_PADDING,y+h/2),value,
                        font=c.font_exact(selector_font(parameter['id'])),fill=WHITE,anchor='lm')
        else:
            _,label_y,_,label_height=AMOUNT_VALUE
            c.draw.text((x+w/2,y+label_y+label_height/2),value,
                        font=c.font_exact(AMOUNT_FONT),fill=WHITE,anchor='mm')
            inset,bar_y,bar_width,bar_height=AMOUNT_SLIDER
            left,right=x+inset,x+inset+bar_width-1
            top,bottom=y+bar_y,y+bar_y+bar_height-1
            middle=left+round((right-left)/2)
            position=left+round((right-left)*max(0,min(1,c.norm(parameter))))
            c.draw.rectangle((left,top,right,bottom),outline=EDGE)
            if position!=middle:
                c.draw.rectangle((min(position,middle),top+2,max(position,middle),bottom-2),fill='#ed2443')
