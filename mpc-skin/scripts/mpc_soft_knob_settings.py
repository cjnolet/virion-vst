"""Settings-only Soft Knob names, live dials and TI destination selectors."""


def build(c):
    ui=c.ui
    # Let the MPC supply its own keyboard. Text is committed through the
    # plugin's effString2Parameter handler, never parsed as a float by Virion.
    data=ui.obj(('version',1),('version',1),
        ('actions',[ui.action('Focus Lost','Focus Lost','Focus Lost')]),('handleName','Data'))
    c.definitions.append(ui.obj(('key','Soft knob text keyboard'),('value',
        ui.overlay_component('TextEditOverlay',data,'ff141517'))))
    name_label=c.label('Soft knob editable name',None,'12 0 344 42',18,'fff4f3ef',
                       kind='Value',align='horizontallyCentred verticallyCentred')
    c.define('SoftKnobNameField',[name_label],[
        ui.action('Mouse Down','Show Overlay','Data','Soft knob text keyboard'),
        ui.action('Enter Pressed','Show Overlay','Data','Soft knob text keyboard')])
    c.draw.text((42,366),'SOFT KNOBS',font=c.font(17,True),fill='#f4f3ef')
    for slot in range(3):
        left=24+416*slot;center=left+200
        c.draw.rounded_rectangle((left,386,left+400,624),radius=8,fill='#212225',outline='#393b40')
        c.draw.rounded_rectangle((left+16,398,left+384,440),radius=5,fill='#141517',outline='#62666e')
        c.children.append(ui.entry(f'Soft Knob {slot+1} name','SoftKnobNameField',
            ui.obj(('version',1),('handleName','Data')),f'{left+16} 398 368 42','Yes','Show','Always',
            remap=[('Data',f'Parameter {c.byid[f"ui.softKnob.name{slot}"]}')]))
        dial=c.byid[f'ui.qlink.{8+slot}'];readout=c.byid[f'ui.qlink.{4+slot}']
        available=c.byid[f'ui.qlink.{12+slot}']
        key=f'SettingsSoftKnob{slot}'
        c.define(key,[ui.entry('Soft knob dial','Knob',ui.knob_filmstrip_data('knob-64-uni.png',127),
                               '0 0 64 64','No','Show','Always')],ui.control_actions('knob overlay'))
        c.children.append(ui.entry(f'Settings Soft Knob {slot+1}',key,
            ui.obj(('version',1),('handleName','Data')),f'{center-32} 450 64 64','Yes','Hide','Always',
            remap=[('Data',f'Parameter {dial}')],invalidating=[f'IndexedEnabling/1/2/Parameter {available}']))
        inactive=ui.entry(f'Inactive Settings Soft Knob {slot+1}','Knob',
            ui.knob_filmstrip_data('knob-64-uni.png',127),f'{center-32} 450 64 64','No','Show','Always',
            remap=[('Data','Fixed/displayRange 0 1 valueRange 0 1 fineIncrement 0.01 coarseIncrement 0.1 defaultValue 0 displayString \'0\' name \'Off\' value 0')],
            invalidating=[f'IndexedEnabling/0/2/Parameter {available}'])
        c.children.append(inactive)
        value=c.label(f'Settings Soft Knob {slot+1} value',None,f'{left+16} 518 368 26',16,
                      'ffaeb0b7',kind='Value',align='horizontallyCentred verticallyCentred')
        remap=next(v for k,v in value if k=='handle remapping')
        remap[:]=ui.obj(('version',1),('map',[ui.obj(('key','Data'),('value',f'Parameter {readout}'))]))
        c.children.append(value)
        destination=c.byid[f'tiModulation.softDestination{slot}']
        dropdown=f'SoftKnobDestination{slot}'
        c.define(dropdown,[
            c.label('Soft knob destination',None,'12 0 320 48',17,'fff4f3ef',kind='Value',align='left verticallyCentred'),
            c.label('Soft knob destination arrow','v','336 0 24 48',17,'ffaeb0b7',align='horizontallyCentred verticallyCentred')],
            [ui.action('Mouse Down','Show Overlay','Data','menu overlay'),
             ui.action('Enter Pressed','Show Overlay','Data','menu overlay')])
        c.draw.rounded_rectangle((left+16,558,left+384,606),radius=5,fill='#141517',outline='#62666e')
        c.children.append(ui.entry(f'Soft Knob {slot+1} destination',dropdown,
            ui.obj(('version',1),('handleName','Data')),f'{left+16} 558 368 48','Yes','Show','Always',
            remap=[('Data',f'Parameter {destination}')]))
        c.mapping[f'Q-Link {slot+1}']=dial


def render(c):
    for slot in range(3):
        left=24+416*slot;center=left+200
        snapshots=c.actual.get('soft_knobs',[])
        current=snapshots[slot] if slot<len(snapshots) else {}
        c.draw.text((center,419),current.get('label',f'Soft Knob {slot+1}'),
                    font=c.font(18),fill='#f4f3ef',anchor='mm')
        c.paste(c.image,'knob-64-uni.png',center-32,450,
                current.get('normal',0) if current.get('available') else 0)
        c.draw.text((center,531),current.get('value',''),font=c.font(16),fill='#aeb0b7',anchor='mm')
        parameter=c.params[c.byid[f'tiModulation.softDestination{slot}']]
        code=round(parameter['default'])
        text=parameter['menuChoices'][code]
        c.draw.text((left+28,582),text,font=c.font(17),fill='#f4f3ef',anchor='lm')

