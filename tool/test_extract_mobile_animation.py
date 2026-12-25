"""Synthetic archive extraction tests, no original assets bundled."""
import struct
import tempfile
from pathlib import Path
import unittest
from extract_mobile_animation import bank_from_img

class BankTest(unittest.TestCase):
    def test_extract_and_reject_truncation(self):
        with tempfile.TemporaryDirectory() as root:
            path=Path(root)/"sample.img"
            header=b"VER2"+struct.pack("<I",1)+struct.pack("<IHH24s",1,1,0,b"test.ifp")
            bank=b"ANP3"+bytes(28)+struct.pack("<I",1)
            bank+=struct.pack("<24sIII",b"Idle",1,0,0)
            bank+=struct.pack("<24sIII",b"Root",4,1,0)+struct.pack("<8h",0,0,0,4096,0,0,0,0)
            path.write_bytes(header.ljust(2048,b"\0")+bank.ljust(2048,b"\0"))
            data,names=bank_from_img(path,"test.ifp")
            self.assertEqual(data,bank); self.assertEqual(names,{"idle"})
            with self.assertRaises(ValueError):bank_from_img(path,"../test.ifp")
            path.write_bytes(header.ljust(2048,b"\0")+bank)
            with self.assertRaises(ValueError):bank_from_img(path,"test.ifp")

if __name__=="__main__":unittest.main()
