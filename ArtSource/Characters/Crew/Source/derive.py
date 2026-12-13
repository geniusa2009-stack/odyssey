"""Blender 4.5, run with -b -P derive.py -- 2 (or 3..6, lineup). Reuses the Master scene directly."""
from pathlib import Path
import sys, copy, gzip, math
import bpy
from mathutils import Vector, Matrix
import numpy as np

root=Path(__file__).resolve().parents[1]
master=root.parent/'Master01'
sys.path[:0]=[str(root/'Source'),str(master/'Source')]
from profiles import crew
import anatomy
from portrait import features

def ramp(a,b,x):
    t=np.clip((x-a)/(b-a),0,1)
    return t*t*(3-2*t)

def derivative(base,p):
    data=root/'SourceData'
    raw=anatomy.obj(anatomy.DATA/'base.obj')[0]
    for name,weight in p['features'].items():
        target=name+'.target.gz'
        source=data/target if (data/target).exists() else anatomy.DATA/target
        with gzip.open(source,'rt') as lines:
            for line in lines:
                if line[0].isdigit():
                    i,*d=line.split()
                    raw[int(i)]+=np.asarray(d,float)*weight
    human=copy.copy(base)
    # Register orbital centres. Constrain the lids, corneal margins, neck seal and cap.
    new=base.xyz(raw)
    eyes=[anatomy.indices(base.faces['joint-'+s+'-eye']) for s in 'lr']
    anchor=lambda a: np.array([a[j].mean(axis=0) for j in eyes]).mean(axis=0)
    new+=anchor(base.points)-anchor(new)
    x,y,z=base.points.T
    orbit=np.hypot((abs(x)-.03)/.020,(z-1.66)/.011)
    lid=1-(1-ramp(.90,1.76,orbit))*ramp(-.09,-.116,y)
    blend=ramp(1.49,1.566,z)*ramp(1.735,1.681,z)*ramp(.031,-.035,y)*lid
    if p is crew[6]:
        # The close cut follows the master temple. Keep the sideburns seated.
        blend*=1-ramp(.049,.068,np.abs(x))*ramp(1.638,1.666,z)
    human.points=base.points+(new-base.points)*blend[:,None]
    human.raw=human.points[:,[0,2,1]]*[1,1,-1]/base.scale+base.origin
    def fit(name):
        if name in ('high-poly','eyelashes/eyelashes02/eyelashes02'):
            return base.fit(name)
        if name.startswith('hair'):
            key=p['hair']
            old=anatomy.DATA
            try:
                anatomy.DATA=data
                hair=base.fit('hair/'+key+'/'+key)
                if key=='afro01':
                    # Break up the linear silhouette along the curly cards.
                    pts=hair[0]
                    v=pts-[0,-.034,1.69]
                    xyz=v.T*143
                    amp=.024*np.sin(xyz[0]+xyz[2])*np.cos(xyz[1]-xyz[2])
                    pts+=v*(amp*ramp(.081,.111,np.linalg.norm(v,axis=1)))[:,None]
                if key=='short03':
                    pts=hair[0]
                    x,y,z=pts.T.copy()
                    front=ramp(-.064,-.124,y)*ramp(1.761,1.659,z)
                    pts[:,2]+=.033*front
                    pts[:,1]+=.003*front
                    pts[:,2]+=.019*ramp(1.625,1.546,z)
                if key=='bob02':
                    # Sweep the fringe past the left temple, clear of the forward sight line.
                    pts=hair[0]
                    x,y,z=pts.T.copy()
                    r=np.hypot(x,y+.047)
                    angle=np.arctan2(x,-y-.047)
                    sweep=ramp(1.735,1.674,z)*ramp(1.545,1.605,z)*ramp(-1.62,-.16,angle)*ramp(.62,.23,angle)
                    turn=angle-.81*sweep
                    pts[:,0]=r*np.sin(turn)
                    pts[:,1]=-.047-r*np.cos(turn)
                    pts[:,2]+=ramp(1.60,1.525,z)*.016
                return hair
            finally:
                anatomy.DATA=old
        samples=anatomy.Anatomy.fit(human,name)
        pts=samples[0]
        if name.startswith('eyebrows'):
            offset=(np.abs(pts[:,0])-.032)/.024
            pts[:,2]=1.675+p['mass']*(pts[:,2]-1.675)+p['arch']*(1.35-offset**2)
        return samples
    human.fit=fit
    return features(human)

def pigmentation(ob,p,index):
    geom=ob.data
    layer=geom.color_attributes['Finish'].data
    mask={}
    rng=np.random.default_rng(822+index)
    for f in geom.polygons:
        if geom.materials[f.material_index].name!='Skin':continue
        for j in f.loop_indices:
            i=geom.loops[j].vertex_index
            if i not in mask:
                x,y,z=geom.vertices[i].co
                a=abs(x)
                cheeks=math.exp(-((a-.036)/.025)**2-((z-1.628)/.013)**2)
                jaw=ramp(1.624,1.58,z+.014*math.cos(45*x))*ramp(1.508,1.554,z)*ramp(-.038,-.10,y)
                beard=p['shadow']*jaw*ramp(.019,.034,math.hypot(x,(z-1.594)*2.3))
                freckles=cheeks*max(0,rng.normal()-.76)*(.12 if index==5 else .027)
                mask[i]=tuple(np.clip(np.array([1,.995,.995])-
                            beard*np.array([1,.88,.66])-freckles*np.array([.72,1,1.18])-
                            cheeks*np.array([.004,.039,.029]),.45,1))+(1.,)
            layer[j].color=mask[i]

def export(ob,rig):
    bpy.ops.object.select_all(action='DESELECT')
    rig.select_set(True)
    ob.select_set(True)
    bpy.context.view_layer.objects.active=rig
    result=bpy.ops.export_scene.fbx(filepath=str(root/'Exchange'/('SK_'+ob.name+'.fbx')),use_selection=True,
        object_types={'ARMATURE','MESH'},apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        axis_forward='-Y',axis_up='Z',add_leaf_bones=False,use_armature_deform_only=False,
        bake_anim=False,use_mesh_modifiers=False,mesh_smooth_type='FACE',colors_type='LINEAR',
        path_mode='STRIP',use_custom_props=False)
    assert 'FINISHED' in result

def shade(src,p):
    key=src.name
    if key not in ('Skin','Eyes','Hair'):return src
    m=src.copy()
    nt=m.node_tree
    bs=nt.nodes['Principled BSDF']
    mix=next(n for n in nt.nodes if n.type=='MIX_RGB')
    if key=='Skin':
        mix.inputs[0].default_value=p['blend']
        area=nt.nodes.new('ShaderNodeVertexColor')
        area.layer_name='Finish'
        for src in [area.outputs['Color'],(*p['tint'],1)]:
            mul=nt.nodes.new('ShaderNodeMixRGB')
            mul.blend_type='MULTIPLY'
            mul.inputs[0].default_value=1
            nt.links.new(mix.outputs[0],mul.inputs[1])
            if isinstance(src,tuple):mul.inputs[2].default_value=src
            else:nt.links.new(src,mul.inputs[2])
            mix=mul
        nt.links.new(mix.outputs[0],bs.inputs['Base Color'])
        rough=nt.nodes.new('ShaderNodeMath')
        rough.operation='MULTIPLY'
        rough.inputs[1].default_value=p['rough']
        nt.links.new(bs.inputs['Roughness'].links[0].from_socket,rough.inputs[0])
        nt.links.new(rough.outputs[0],bs.inputs['Roughness'])
        next(n for n in nt.nodes if n.type=='VECT_MATH').inputs[3].default_value=16*p['pores']
    else:
        mix.inputs[2].default_value=(*(p['iris'] if key=='Eyes' else p['strands']),1)
        if key=='Hair':
            h=p['hair']
            if h=='afro01':
                bs.inputs['Specular IOR Level'].default_value=.072
                bs.inputs['Roughness'].default_value=.81
            mix.inputs[1].links[0].from_node.image=bpy.data.images.load(str(root/'SourceData/hair'/h/(h+'.png')),check_existing=True)
            for link in list(bs.inputs['Normal'].links):nt.links.remove(link)
    return m

def construct(base,i,save=False):
    p=crew[i]
    rig=bpy.data.objects['Armature']
    mats={m.name:m for m in bpy.data.materials}
    head,hair=derivative(base,p)
    assert len(head.shapes)==6 and all(head.shapes.values())
    a=np.asarray(head.pos)
    assert np.isfinite(a).all() and 1.75<a[:,2].max()<1.792 and np.abs(a[:,0]).max()<.126
    for vec in ((0,-1,0),(.707,-.707,0),(1,0,0)):
        extent=np.ptp(a@np.array(vec))
        assert .121<extent<.331,extent
    pair=[]
    for k,part in enumerate([head,hair]):
        part.name=('C%02d_Head'%i) if not k else 'Hair_'+p['hair']
        ob=part.finish(rig,mats,bpy.context.scene.collection)
        if not k:pigmentation(ob,p,i)
        ob.data.transform(Matrix.Scale(100,4),shape_keys=True)
        bpy.context.view_layer.update()
        assert len(ob.vertex_groups)==len(rig.data.bones)==55
        if save and (not k or i!=6): export(ob,rig)
        for j,m in enumerate(ob.data.materials):ob.data.materials[j]=shade(m,p)
        pair.append(ob)
    print('FIT',i,len(a),np.round(a.min(0),4),np.round(a.max(0),4),len(hair.faces),flush=True)
    return pair

def studio():
    # Reuse the exact light rig and material response in the master review.
    review=master/'Source/review.py'
    scope={'__file__':str(review)}
    source=review.read_text().split('\npose()')[0]
    exec(compile(source,str(review),'exec'),scope)
    return scope

def render(s,shot,pos,target,w,h,samples):
    camera=s['camera']
    camera.location=pos
    s['aim'](camera,target)
    scene=s['scene']
    scene.cycles.samples=samples
    scene.render.resolution_x=w
    scene.render.resolution_y=h
    scene.render.filepath=str(root/'Evidence'/(shot+'.png'))
    bpy.ops.render.render(write_still=True)

def main(mode):
    s=studio()
    rig=s['rig']
    rig.hide_set(False)
    a=anatomy.Anatomy()
    master_pair=[bpy.data.objects[n] for n in ('Head','Hair')]
    if mode!='lineup':
        for ob in master_pair:ob.hide_render=True
        i=int(mode)
        construct(a,i,True)
        s['pose']()
        render(s,'Crew_%02d'%i,((24 if i%2==0 else -23),-80,167),(0,-7,163.6),600,656,14)
        return
    pairs=[master_pair]+[construct(a,i) for i in crew]
    s['pose']()
    # One linked uniform and one armature per pose. Same shoulder span and leg
    # changes as the game. Keep the foot plane at zero while moving the pelvis.
    suit=bpy.data.objects['Flight']
    scene=s['scene']
    for i,parts in enumerate(pairs,1):
        skel=rig.copy()
        scene.collection.objects.link(skel)
        body=suit.copy()
        scene.collection.objects.link(body)
        p=crew.get(i,{'legs':0,'width':1})
        for ob in parts+[body]:
            ob.parent=skel
            next(m for m in ob.modifiers if m.type=='ARMATURE').object=skel
        skel.location.x=(i-3.5)*79
        skel.location.z=p['legs']
        for side in 'lr':
            for name in ('calf','foot','upperarm'):
                bone=skel.pose.bones[name+'_'+side]
                d=bone.bone.head_local-bone.parent.bone.head_local
                delta=(p['width']-1) if name=='upperarm' else p['legs']/(2*d.length)
                bone.location=bone.bone.matrix_local.to_3x3().inverted()@(d*delta)
    suit.hide_render=True
    for ob in list(scene.objects):
        if ob.type=='LIGHT':
            ob.location*=2.45
            ob.location.z-=180
            s['aim'](ob,(0,0,108))
            ob.data.energy*=5.65
            ob.data.size*=2
    s['camera'].data.lens=85
    render(s,'Lineup',(0,-1150,111),(0,0,90),2160,930,12)

if __name__=='__main__':main(sys.argv[sys.argv.index('--')+1])
