"""Build a separate WAD UF2 and a combined firmware+WAD UF2, without sharing game data."""
from pathlib import Path
import argparse, struct, zlib
ROOT=Path(__file__).resolve().parents[1]
ADDRESS=0x10100000
FLASH_END=0x11000000
FAMILY=0xe48bff59

def validate_wad(data):
    if len(data)<12 or data[:4]!=b'IWAD': raise ValueError('Expected a Doom IWAD, not a mod PWAD')
    count,directory=struct.unpack_from('<II',data,4)
    if directory>len(data) or count>(len(data)-directory)//16: raise ValueError('WAD directory is outside the file')
    for i in range(count):
        offset,size=struct.unpack_from('<II',data,directory+i*16)
        if offset>len(data) or size>len(data)-offset: raise ValueError('WAD lump is outside the file')

def make_payload(data,name):
    validate_wad(data)
    name=name.lower()
    if name not in ('doom.wad','doom1.wad','doom2.wad','tnt.wad','plutonia.wad'):
        raise ValueError('Use the original IWAD name: doom.wad, doom1.wad, doom2.wad, tnt.wad or plutonia.wad')
    if len(data)>FLASH_END-ADDRESS-64: raise ValueError('WAD exceeds the reserved 15 MiB flash partition')
    return struct.pack('<8sII32s16x',b'DWADRP23',len(data),zlib.crc32(data),name.encode())+data

def blocks_for(payload):
    count=(len(payload)+255)//256
    result=[]
    for i in range(count):
        data=payload[i*256:(i+1)*256].ljust(256,b'\0')
        header=struct.pack('<8I',0x0a324655,0x9e5d5157,0x2000,ADDRESS+i*256,256,i,count,FAMILY)
        result.append(header+data+b'\0'*220+struct.pack('<I',0x0ab16f30))
    return result

def combine(firmware,assets):
    if not firmware or len(firmware)%512: raise ValueError('Invalid firmware UF2 size')
    blocks=[firmware[i:i+512] for i in range(0,len(firmware),512)]
    for block in blocks:
        fields=struct.unpack_from('<8I',block)
        if fields[:2]!=(0x0a324655,0x9e5d5157) or fields[7]!=FAMILY: raise ValueError('Expected RP2350 ARM secure firmware')
        if not (0x10000000<=fields[3] and fields[3]+fields[4]<=ADDRESS): raise ValueError('Firmware overlaps reserved WAD flash partition')
    blocks+=assets
    result=bytearray()
    for i,block in enumerate(blocks):
        block=bytearray(block)
        struct.pack_into('<II',block,20,i,len(blocks))
        result+=block
    return result

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--wad',help='WAD inside assets/; automatically selected if exactly one exists')
    args=parser.parse_args()
    directory=(ROOT/'assets').resolve()
    if args.wad:
        path=(ROOT/args.wad).resolve()
        if not path.is_relative_to(directory): parser.error('WAD must be inside this project assets directory')
    else:
        candidates=[p for p in directory.iterdir() if p.is_file() and p.suffix.lower()=='.wad']
        if len(candidates)!=1: parser.error('Place exactly one WAD in assets/, or select it with --wad assets/DOOM.WAD')
        path=candidates[0].resolve()
        if not path.is_relative_to(directory): parser.error('WAD symlink points outside assets/')
    data=path.read_bytes()
    payload=make_payload(data,path.name)
    output=ROOT/'build/pico'
    firmware=(output/'doom_pico.uf2').read_bytes()
    assets=blocks_for(payload)
    combined=combine(firmware,assets)
    output.joinpath('doom_wad.uf2').write_bytes(b''.join(assets))
    output.joinpath('doom_complete.uf2').write_bytes(combined)
    print(f'Packed {path.name}: {len(data):,} bytes at flash offset 1 MiB')
    print('Upload build/pico/doom_complete.uf2 (firmware + game data together).')
if __name__=='__main__': main()
