"""Original synthetic tests for the offline mobile texture reader."""
import struct
import tempfile
import unittest
from pathlib import Path
from mobile_texture_records import decode_block_runs,choose_layout,load_texture_index,read_base_pixels

class MobileTextureTests(unittest.TestCase):
    def test_runs_and_bounds(self):
        a=b"abcdefgh"; b=b"ijklmnop"
        self.assertEqual(decode_block_runs(a+b"\x01\x03"+b,1,8,32),a+b*3)
        self.assertIsNone(decode_block_runs(b"\x01\x00"+a,1,8,32))
        self.assertIsNone(decode_block_runs(b"\x01\xff"+a,1,8,32))
        self.assertIsNone(decode_block_runs(b"\x01\x03"+a[:-1],1,8,32))
        self.assertIsNone(decode_block_runs(a,256,8,32))
        self.assertEqual(choose_layout(a,0,4,4),(8,8))
        self.assertEqual(choose_layout(b"\x01\x03"+a,1,4,4),(8,24))

    def test_index_and_affiliates(self):
        a=b"abcdefgh"; b=b"ijklmnop"
        meta=('cat=0 name=Default\n'
              '"raw" width=4 height=4\n'
              '"run" width=4 height=4\n'
              '"alias" "affiliate=run"\n'
              '"cycle1" "affiliate=cycle2"\n'
              '"cycle2" "affiliate=cycle1"\n').encode()
        raw=struct.pack("<IHHII",0,4,0x8004,len(a)+4,0)+a
        enc=b"\x01\x03"+b
        run=struct.pack("<IHHII",0,4,0x8004,len(enc)+4,1)+enc
        body=raw+run
        table=struct.pack("<6I",len(body),0,len(raw),0xffffffff,0xffffffff,0xffffffff)
        table_offset=64+len(meta);data_offset=table_offset+len(table)
        header=struct.pack("<16I",0x31435352,1,64,data_offset+len(body),5,2,64,len(meta),0,table_offset,len(table),0,data_offset,len(body),data_offset+len(body),0)
        with tempfile.TemporaryDirectory() as temp:
            p=Path(temp)/"synthetic.bin";p.write_bytes(header+meta+table+body)
            index,stats=load_texture_index(p)
            self.assertEqual(set(index),{"raw","run","alias"})
            self.assertEqual(index["run"],index["alias"])
            self.assertEqual(stats["raw_records"],1)
            self.assertEqual(stats["rle_records"],1)
            with p.open("rb") as f:
                self.assertEqual(read_base_pixels(f,index["raw"]),a)
                self.assertEqual(read_base_pixels(f,index["alias"]),b)
            p.write_bytes(p.read_bytes()[:-1])
            with self.assertRaises(ValueError):load_texture_index(p)
if __name__=="__main__":unittest.main()
