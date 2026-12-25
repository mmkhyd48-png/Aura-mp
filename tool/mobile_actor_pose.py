"""Bake a user-owned skinned pedestrian's original rest pose upright.

The mobile source may store the skeleton in a non-Z-up basis. Use the actual
named head, feet and thigh joints to derive the actor basis; do not guess an
orientation from the model's bounding box.
"""
import math

def dot(a,b):return sum(x*y for x,y in zip(a,b))
def sub(a,b):return tuple(x-y for x,y in zip(a,b))
def mul(a,s):return tuple(x*s for x in a)
def unit(v):
    length=math.sqrt(dot(v,v))
    if not math.isfinite(length) or length<1e-7:raise ValueError("degenerate pedestrian basis")
    return mul(v,1/length)
def cross(a,b):return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def point(t,v):return tuple(t[3][i]+sum(t[j][i]*v[j] for j in range(3)) for i in range(3))
def vector(t,v):return tuple(sum(t[j][i]*v[j] for j in range(3)) for i in range(3))
def compose(a,b):return tuple(vector(a,v) for v in b[:3])+(point(a,b[3]),)

def bake_static_pedestrian(clump, Vector, Matrix, Frame, Sphere):
    if len(clump.atomic_list)!=1 or len(clump.geometry_list)!=1:
        raise ValueError("static skinned pedestrian needs one original atomic/mesh")
    geometry=clump.geometry_list[0]
    skin=geometry.extensions.get("skin")
    if not skin:raise ValueError("missing original skin binding")
    frames=clump.frame_list
    worlds=[]
    named={}
    palette_ids={}
    hierarchy=None
    for i,frame in enumerate(frames):
        local=tuple(tuple(v) for v in frame.rotation_matrix)+(tuple(frame.position),)
        if frame.parent>=i or frame.parent < -1:raise ValueError("invalid frame order")
        worlds.append(compose(worlds[frame.parent],local) if frame.parent>=0 else local)
        if frame.name:named[frame.name.strip().lower()]=i
        if frame.bone_data:
            palette_ids[frame.bone_data.header.id]=i
            if frame.bone_data.bones:
                if hierarchy is not None:raise ValueError("multiple bone hierarchies")
                hierarchy=frame.bone_data.bones
    if hierarchy is None or len(hierarchy)!=skin.num_bones or len(skin.bone_matrices)!=skin.num_bones:
        raise ValueError("incomplete original skin hierarchy")
    palette=[None]*skin.num_bones
    for bone in hierarchy:
        if bone.id not in palette_ids or not 0<=bone.index<len(palette) or palette[bone.index] is not None:
            raise ValueError("invalid original bone mapping")
        inverse=tuple(tuple(row[:3]) for row in skin.bone_matrices[bone.index])
        palette[bone.index]=compose(worlds[palette_ids[bone.id]],inverse)
    def joint(name):
        if name not in named:raise ValueError("pedestrian lacks named "+name+" joint")
        return worlds[named[name]][3]
    feet=mul(tuple(a+b for a,b in zip(joint("l foot"),joint("r foot"))),.5)
    up=unit(sub(joint("head"),feet))
    raw_right=sub(joint("r thigh"),joint("l thigh"))
    right=unit(sub(raw_right,mul(up,dot(raw_right,up))))
    forward=unit(cross(up,right))
    if len(skin.vertex_bone_indices)!=len(geometry.vertices) or len(skin.vertex_bone_weights)!=len(geometry.vertices):
        raise ValueError("skin vertex count mismatch")
    posed=[];normals=[]
    for i,v in enumerate(geometry.vertices):
        influences=list(zip(skin.vertex_bone_indices[i],skin.vertex_bone_weights[i]))
        if any(not math.isfinite(w) or w<0 or (w>0 and not 0<=index<len(palette)) for index,w in influences):
            raise ValueError("invalid original skin influence")
        weight=sum(w for _,w in influences)
        if weight<=0:raise ValueError("unweighted vertex")
        p=[0.,0.,0.];n=[0.,0.,0.]
        for index,w in influences:
            if not w:continue
            if palette[index] is None:raise ValueError("missing bone palette entry")
            transformed=point(palette[index],v)
            for axis in range(3):p[axis]+=transformed[axis]*w/weight
            if geometry.normals:
                transformed=vector(palette[index],geometry.normals[i])
                for axis in range(3):n[axis]+=transformed[axis]*w/weight
        local=sub(p,feet)
        posed.append([dot(local,right),dot(local,forward),dot(local,up)])
        if geometry.normals:normals.append(Vector(*unit((dot(n,right),dot(n,forward),dot(n,up)))))
    floor=min(p[2] for p in posed)
    for p in posed:p[2]-=floor
    if not all(math.isfinite(v) for p in posed for v in p):raise ValueError("nonfinite posed vertex")
    geometry.vertices=[Vector(*p) for p in posed]
    geometry.normals=normals
    lo=[min(p[i] for p in posed) for i in range(3)];hi=[max(p[i] for p in posed) for i in range(3)]
    center=[(a+b)/2 for a,b in zip(lo,hi)]
    radius=max(math.dist(p,center) for p in posed)
    geometry.bounding_sphere=Sphere(*center,radius)
    geometry.extensions.pop("skin",None)
    frame=Frame()
    frame.name="static_ped"
    frame.rotation_matrix=Matrix(Vector(1,0,0),Vector(0,1,0),Vector(0,0,1))
    frame.position=Vector(0,0,0)
    clump.frame_list=[frame];clump.atomic_list[0].frame=0
