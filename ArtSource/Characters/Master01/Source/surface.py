"""ODYSSEY textile, anodized fastener, optical and skin materials."""
import bpy
from anatomy import DATA, ROOT
import numpy as np

# Scene linear reflectances. Fabric and fittings share a single vertex-colour draw.
DYE = {
    'Shell': (.62,.657,.68), 'Stone': (.33,.39,.43), 'Flex': (.026,.037,.05),
    'Ink': (.009,.015,.023), 'Webbing': (.057,.084,.105), 'Tape': (.125,.17,.19),
    'Signal': (.93,.19,.028), 'Steel': (.29,.32,.34), 'Tab': (.033,.50,.63),
    'Field': (.16,.215,.205), 'Undershirt': (.087,.125,.16), 'Ivory': (.79,.80,.78),
    'Gum': (.32,.145,.102), 'Teeth': (.56,.51,.41), 'Glove': (.075,.094,.113),
}
SOURCES={
    'Skin':'skins/middleage_caucasian_male/middleage_lightskinned_male_diffuse.png',
    'Eyes':'brown_eye.png', 'Hair':'hair/short02/short02_diffuse.png',
    'Brows':'eyebrows/eyebrow003/eyebrow003.png',
    'Lashes':'eyelashes/eyelashes02/eyelashes02.png',
    'Boots':'clothes/shoes04/shoes04_diffuse.png',
}
def relief(name, size):
    """Tileable detail normal with roughness in alpha, independent of colour UVs."""
    rng = np.random.default_rng(1903)
    y,x = np.indices((size,size)) * (2*np.pi/size)
    wave=np.sin(32*x+32*y)
    if name=='Weave':
        z=.105*np.sin(64*x)*np.cos(64*y)+.065*wave+.018*rng.normal(size=x.shape)
        rough=.64+.035*wave
    else:
        z=rng.normal(0,.046,x.shape)
        for axis in (0,1):
            z=(np.roll(z,1,axis)+2*z+np.roll(z,-1,axis))*.25
        z+=.007*np.cos(7*x+np.sin(9*y))*np.sin(32*y)
        rough=.47+.034*np.cos(4*x)*np.cos(5*y)+z*.44
    n=np.stack([(np.roll(z,1,i)-np.roll(z,-1,i)) for i in (1,0)]+[np.ones_like(z)],-1)
    n /= np.linalg.norm(n,axis=-1,keepdims=True)
    buf=np.concatenate([n*.5+.5,rough[...,None]],-1).astype('float32')
    img=bpy.data.images.new(name,width=size,height=size,alpha=True)
    img.colorspace_settings.name='Non-Color'
    img.alpha_mode='CHANNEL_PACKED'
    img.pixels.foreach_set(buf.ravel())
    img.filepath_raw=str(ROOT/'Exchange'/(name+'.png'))
    img.file_format='PNG'
    img.save()
    return img

def materials():
    micro=relief('Dermis',256)
    weave=relief('Weave',256)
    results={}
    for label in ['Suit','Skin','Hair','Eyes','Brows','Lashes','Boots','Visor','Wetline']:
        mat=bpy.data.materials.new(label)
        results[label]=mat
        mat.use_nodes=True
        nodes=mat.node_tree.nodes
        link=mat.node_tree.links.new
        bs=nodes.get('Principled BSDF')
        bs.inputs['Roughness'].default_value={'Eyes':.21,'Wetline':.095,'Visor':.14,'Hair':.68,'Skin':.465}.get(label,.66)
        if label in SOURCES:
            img=nodes.new('ShaderNodeTexImage')
            img.location=(-750,300)
            img.image=bpy.data.images.load(str(DATA/SOURCES[label]),check_existing=True)
            color=img.outputs['Color']
            if label=='Skin':
                dark=nodes.new('ShaderNodeTexImage')
                dark.image=bpy.data.images.load(str(DATA/'skins/middleage_african_male/middleage_darkskinned_male_diffuse.png'))
                dark.location=(-750,610)
                mix=nodes.new('ShaderNodeMixRGB')
                mix.location=(-410,380)
                mix.inputs[0].default_value=.57
                link(color,mix.inputs[1])
                link(dark.outputs[0],mix.inputs[2])
                color=mix.outputs[0]
                bs.inputs['Subsurface Weight'].default_value=.05
                bs.inputs['Subsurface Scale'].default_value=.10
            if label in ('Hair','Brows','Lashes','Eyes'):
                if label!='Eyes':
                    link(img.outputs['Alpha'],bs.inputs['Alpha'])
                tint=nodes.new('ShaderNodeMixRGB')
                tint.blend_type='MULTIPLY'
                tint.location=(-240,220)
                tint.inputs[0].default_value=1
                tint.inputs[2].default_value={'Hair':(.31,.29,.26,1),'Eyes':(.73,.70,.66,1)}.get(label,(.24,.21,.2,1))
                link(color,tint.inputs[1])
                color=tint.outputs[0]
            link(color,bs.inputs['Base Color'])
            if label=='Hair':
                normal_map=nodes.new('ShaderNodeTexImage')
                normal_map.image=bpy.data.images.load(str(DATA/'hair/short02/short02_normal.png'))
                normal_map.image.colorspace_settings.name='Non-Color'
                normal_map.location=(-800,-160)
                comb=nodes.new('ShaderNodeNormalMap')
                comb.location=(-400,-120)
                comb.inputs['Strength'].default_value=.63
                link(normal_map.outputs[0],comb.inputs[1])
                link(comb.outputs[0],bs.inputs['Normal'])
                bs.inputs['Specular IOR Level'].default_value=.2
            if label=='Eyes':
                bs.inputs['Coat Weight'].default_value=.65
                bs.inputs['Coat Roughness'].default_value=.065
        if label=='Suit':
            attr=nodes.new('ShaderNodeVertexColor')
            attr.layer_name='Finish'
            attr.location=(-520,380)
            link(attr.outputs['Color'],bs.inputs['Base Color'])
            link(attr.outputs['Alpha'],bs.inputs['Metallic'])
        if label in ('Skin','Suit'):
            tex=nodes.new('ShaderNodeTexCoord')
            tex.location=(-1250,-230)
            mapping=nodes.new('ShaderNodeVectorMath')
            mapping.operation='SCALE'
            mapping.inputs[3].default_value=16 if label=='Skin' else 6
            mapping.location=(-1050,-230)
            link(tex.outputs['UV'],mapping.inputs[0])
            bump=nodes.new('ShaderNodeTexImage')
            bump.image=micro if label=='Skin' else weave
            bump.location=(-830,-230)
            link(mapping.outputs[0],bump.inputs['Vector'])
            normal=nodes.new('ShaderNodeNormalMap')
            normal.location=(-430,-230)
            normal.inputs['Strength'].default_value=.62
            link(bump.outputs[0],normal.inputs['Color'])
            link(normal.outputs['Normal'],bs.inputs['Normal'])
            link(bump.outputs['Alpha'],bs.inputs['Roughness'])
        if label in ('Wetline','Visor'):
            bs.inputs['Base Color'].default_value=(.31,.51,.58,1) if label=='Visor' else (.48,.51,.55,1)
            bs.inputs['Transmission Weight'].default_value=.56
            bs.inputs['Alpha'].default_value=.19 if label=='Visor' else .092
            bs.inputs['IOR'].default_value=1.4
        if label=='Skin':
            mat.diffuse_color=(.54,.31,.218,1)
    return results
