"""Restore build inputs from the matching FX323r1 mod plugin. Usage: python scripts/prepare-fx323r1.py path/to/mhw_ls_rebuild.nro"""
from pathlib import Path
import sys, hashlib
def sha(b):return hashlib.sha256(b).hexdigest().upper()
plugin=Path(sys.argv[1]).read_bytes()
if sha(plugin)!='43E6EB66008D519D3D53B4E01FC87FC74F4FCBF40B8BD60312BCE65B7790A432':raise SystemExit('Expected default FX323r1 Windows plugin')
dest=Path(__file__).resolve().parents[1]/'integration/src'
assets={
  "boost_hud_nvn.rgba": [
    807647,
    19505152,
    "66D1CB96F48E133EDF9787F28D30C3D62AC82CD334B1C19B821434A26F9A4D48"
  ],
  "parry_smoke.rgba": [
    21451630,
    49152,
    "E3E3F0F063A37C7C5081F8479E0AC482444684D9118573A1AAD2167C8AC13AB1"
  ],
  "pursuit_arc14.rgba": [
    21500820,
    131072,
    "8AC34C6F165B931DA13F5F4D7B7C5B34832F76DA84420604364A76C54211CE6B"
  ],
  "pursuit_atlas.rgba": [
    20312857,
    614400,
    "2D51F7D1F9E3AE75C12F322389A8E169AE01BF424D6B4F055FC18AF646ED2650"
  ],
  "pursuit_ember.rgba": [
    20927299,
    524288,
    "34BBAB6F72659700621570475F0EC529B3C98ECA0A747035BD841B938DAEB512"
  ]
}
for name,(offset,size,digest) in assets.items():
    dst=dest/name
    data=plugin[offset:offset+size]
    if sha(data)!=digest:raise SystemExit('Invalid asset '+name)
    if dst.exists() and dst.read_bytes()!=data:raise SystemExit('Refusing to replace modified '+name)
    dst.write_bytes(data)
