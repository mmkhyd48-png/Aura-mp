"""Synthetic stale-length metadata test; no original vehicle data bundled."""
import struct
import unittest
from mobile_vehicle_container import repair_vehicle_container,repair_world_container
VERSION=0x1803ffff
def chunk(kind,body,extra=0):return struct.pack("<III",kind,len(body)+extra,VERSION)+body
def fixture():
    geometry=chunk(0xf,chunk(1,bytes(40)),8)
    geometries=chunk(0x1a,chunk(1,struct.pack("<I",1))+geometry,8)
    atomic=chunk(0x14,chunk(1,struct.pack("<4I",0,0,5,0)))
    return chunk(0x10,chunk(1,struct.pack("<3I",1,0,0))+geometries+atomic,8)
class RepairTest(unittest.TestCase):
    def test_actual_lengths(self):
        data=fixture();out=repair_vehicle_container(data)
        self.assertEqual(len(out),len(data))
        self.assertEqual(struct.unpack_from("<I",out,4)[0],len(out)-12)
        self.assertEqual(struct.unpack_from("<I",out,40)[0],80)
        self.assertEqual(struct.unpack_from("<I",out,68)[0],52)
        self.assertEqual(out[-16:],data[-16:])
    def test_expanded_world_lengths_only(self):
        data=bytearray(fixture())
        struct.pack_into("<I",data,68,48)
        with self.assertRaises(ValueError):repair_vehicle_container(bytes(data))
        out=repair_world_container(bytes(data))
        self.assertEqual(struct.unpack_from("<I",out,68)[0],52)
        self.assertEqual(out[-16:],data[-16:])
    def test_implausible_world_growth_rejected(self):
        data=bytearray(fixture())
        struct.pack_into("<I",data,68,1)
        with self.assertRaises(ValueError):repair_world_container(bytes(data))
    def test_missing_atomic_rejected(self):
        with self.assertRaises(ValueError):repair_vehicle_container(fixture()[:-8])
    def test_invalid_atomic_count_rejected(self):
        bad=bytearray(fixture());struct.pack_into("<I",bad,24,2)
        with self.assertRaises(ValueError):repair_vehicle_container(bytes(bad))
if __name__=="__main__":unittest.main()
