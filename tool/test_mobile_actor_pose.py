"""Synthetic Y-up skin conversion checks; no proprietary asset dependency."""
from types import SimpleNamespace as NS
import unittest
from mobile_actor_pose import bake_static_pedestrian

def vec(*v): return tuple(v)
def mat(*v): return tuple(v)
identity=((1,0,0),(0,1,0),(0,0,1))
def frame(name='', pos=(0,0,0), bone_id=None):
    return NS(name=name,position=pos,rotation_matrix=identity,parent=-1,
              bone_data=NS(header=NS(id=bone_id),bones=[]) if bone_id is not None else None)

def fixture():
    frames=[frame('head',(0,2,0),0),frame('l foot',(-.3,0,0),1),
            frame('r foot',(.3,0,0),2),frame('l thigh',(-.3,1,0),3),
            frame('r thigh',(.3,1,0),4)]
    frames[0].bone_data.bones=[NS(id=i,index=i) for i in range(5)]
    inverse=[tuple(tuple(v)+(0,) for v in identity)+(tuple(-x for x in f.position)+(1,),) for f in frames]
    skin=NS(num_bones=5,bone_matrices=inverse,
            vertex_bone_indices=[(0,1),(1,2),(3,4)],
            vertex_bone_weights=[(.6,.401),(1,0),(.5,.5)])
    geometry=NS(vertices=[(0,2,0),(-.3,0,0),(.3,0,0)],
                normals=[(0,1,0)]*3,extensions={'skin':skin})
    return NS(frame_list=frames,geometry_list=[geometry],atomic_list=[NS(frame=0)])

class PoseTest(unittest.TestCase):
    def bake(self,c):
        bake_static_pedestrian(c,vec,mat,frame,vec)
    def test_upright_normalized_pose(self):
        c=fixture(); self.bake(c); g=c.geometry_list[0]
        self.assertAlmostEqual(g.vertices[0][2],2)
        self.assertAlmostEqual(g.vertices[1][2],0)
        self.assertAlmostEqual(g.vertices[2][0],.3)
        self.assertEqual(g.normals[0],(0,0,1))
        self.assertNotIn('skin',g.extensions)
        self.assertEqual(len(c.frame_list),1)
    def test_missing_joint(self):
        c=fixture(); c.frame_list[0].name=''
        with self.assertRaises(ValueError): self.bake(c)
    def test_bad_bone_index(self):
        c=fixture(); c.geometry_list[0].extensions['skin'].vertex_bone_indices[0]=(9,1)
        with self.assertRaises(ValueError): self.bake(c)

if __name__=='__main__': unittest.main()
