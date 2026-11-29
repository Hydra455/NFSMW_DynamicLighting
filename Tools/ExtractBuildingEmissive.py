import argparse
import mmap
from pathlib import Path

import ExtractWindowTextures as textures


EXTRA_SIGNS = {'SGN_ARTS_CENTER','SGN_BAITANDTACKLE_JF','SGN_BNB_EA','SGN_CAMDENCHOWDER','SGN_CREATIX','SGN_JILBERSON\'S_RJ','SGN_LAKESIDELODGE_EA','SGN_MANNSIGN','SGN_MW_BANK_EA','SGN_OMEGA_EA','SGN_RADIOSTATION','SGN_ROSEBELLE_EA','SGN_ROSEWOODCENTER','SGN_SOLOPETSTUFF','SGN_STADIUMTEXT','SGN_TC_STADIUMSIGN'}

def category(name):
    if name.startswith('ARC_CONCESIONSTAND'):
        return 'ConcessionSign'
    if name in EXTRA_SIGNS:
        return 'ShopSign'
    if name == 'ARC_FERRISWHEEL':
        return 'WheelTrim'
    if name == 'ARC_ROLLERCOASTERB':
        return 'CoasterTrim'
    if name.startswith(('SGN_BOBSLOBSTER','SGN_CITYEAST_RISTORANTE','SGN_ETHNIC_HOTEL','SGN_MOTEL_A','SGN_SEAFOODA','SGN_SHOPPING','SGN_TRUCKSALE','SGN_HOSPITALROOFTOP','SGN_HOSPITALROSE','SGN_BANKOFROCKPORT','SGN_COFFEESHOP','SGN_CITYEAST_CAFE','SGN_MW_LITALY','SGN_BAKERY','SGN_BOOKSTORE','SGN_GROCERYSTORE','SGN_SANDWICHES','SGN_STEAKHOUSE','SGN_CT_ANTIQUE','SGN_CT_CARWASH','SGN_CT_MAMADINNER','SGN_CT_SEW','SGN_CT_BIGG2','SGN_ETHNIC_PAWNSHOP','SGN_ETNIC_ALFONSO','SGN_SLTOWER','SGN_SPORTSCENTRE','SGN_WATERPARK','OBJ_DONUTSIGN','ARC_STRIPMALL_SIGNA','ARC_DONUTSHOPSIGN','ARC_PETROTECHSIGN')):
        return 'ShopSign'
    if name.startswith('SGN_NEON'):
        return 'VertexNeon'
    if name.startswith(('ANM_BILLBOARDLITES', 'ANM_ROCKETGIRL', 'SGN_TICKER')) or name=='SGN_LIGHT_001':
        return 'AnimatedLight'
    if (name.startswith('ADS_') and name != 'ADS_CINGULAR_RTB_W_BARS') or name.startswith(('OBJ_MOVIEPOSTER', 'SGN_CSQUARE_', 'OBJ_GASSTATIONPRICESIGN')):
        return 'Advertisement'
    return None


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('stream', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    textures.candidate = lambda name: category(name) is not None
    with args.stream.open('rb') as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as data:
        records = textures.extract(data)
    if not records:
        raise SystemExit('No matching stock texture records')
    lines = ['#pragma once', '', 'enum class EmissiveMode { Advertisement, VertexNeon, AnimatedLight, ShopSign, WheelTrim, CoasterTrim, ConcessionSign };', 'struct EmissiveTextureKey { UINT width,height; D3DFORMAT format; uint32_t hash; EmissiveMode mode; const char* name; };', 'constexpr EmissiveTextureKey emissiveTextures[]{']
    for (w, h, fmt, hash_id), name in sorted(records.items()):
        lines.append(f'    {{{w},{h},D3DFMT_{fmt},0x{hash_id:08X}u,EmissiveMode::{category(name)},"{name}"}},')
    lines.append('};')
    args.output.write_text('\n'.join(lines)+'\n', encoding='utf-8')
    print(f'{len(records)} verified texture fingerprints')


if __name__ == '__main__':
    main()
