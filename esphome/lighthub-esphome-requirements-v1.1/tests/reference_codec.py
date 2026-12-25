"""Synthetic reference codec, not production implementation or capture."""
import json, struct
from pathlib import Path

def encode_id(subj, device, typ, status):
    if not (0 <= subj <= 65535 and 0 <= device <= 255 and 0 <= typ <= 15 and status in (0,1)): raise ValueError('id fields')
    return subj | device<<16 | typ<<24 | status<<28

def encode(ident, dlc, rtr, hop, data):
    if not (0 <= ident <= 0x1fffffff and 0 <= dlc <= 8 and rtr in (0,1) and hop in (0,1) and len(data)==(0 if rtr else dlc)): raise ValueError('frame')
    return struct.pack('<2sBBIBB', b'LH', 1, rtr, ident, dlc, hop)+data

def decode(blob):
    if len(blob)<10: raise ValueError('short')
    magic,ver,flag,ident,dlc,hop=struct.unpack('<2sBBIBB',blob[:10])
    if magic!=b'LH' or ver!=1 or flag not in (0,1): raise ValueError('header')
    data=blob[10:]
    if encode(ident,dlc,flag,hop,data)!=blob: raise ValueError('frame')
    return ident,dlc,flag,hop,data

def main():
    p=Path(__file__).with_name('reference_vectors.json')
    for v in json.loads(p.read_text())['vectors']:
        ident=encode_id(*v['fields']); assert ident==int(v['id'],16)
        data=bytes.fromhex(v['payload']); expected=bytes.fromhex(v['envelope'])
        assert encode(ident,v['dlc'],v['rtr'],v['hop'],data)==expected
        assert decode(expected)==(ident,v['dlc'],v['rtr'],v['hop'],data)
    valid=encode(0x0101003f,1,0,1,b'x')
    for bad in [valid[:-1],valid+b'x',b'XX'+valid[2:],valid[:2]+b'\x02'+valid[3:],valid[:3]+b'\x80'+valid[4:],valid[:7]+b'\x80'+valid[8:],valid[:8]+b'\x09'+valid[9:],valid[:9]+b'\x02'+valid[10:]]:
        try: decode(bad)
        except ValueError: continue
        raise AssertionError('accepted malformed frame')
    print('PASS: synthetic candidate vectors + malformed envelopes (not hardware evidence)')
if __name__=='__main__': main()
