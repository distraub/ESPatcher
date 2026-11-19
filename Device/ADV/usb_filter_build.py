"""Recompile only IDF host/enumerator with its official enumeration filter enabled."""
Import("env")
from pathlib import Path
import hashlib,json
project=Path(env.subst("$PROJECT_DIR"))
root=project/"ThirdParty/esp-idf-usb-filter"
if not root.exists():root=project.parent/"ThirdParty/esp-idf-usb-filter"
digests=json.loads((root/"SHA256.json").read_text())
digests.update(json.loads((root/"PATCHED-SHA256.json").read_text()))
for name,digest in digests.items():
    if hashlib.sha256((root/name).read_bytes()).hexdigest()!=digest:
        raise RuntimeError("Vendored USB source checksum mismatch: "+name)
env.Append(CPPDEFINES=[("CONFIG_USB_HOST_ENABLE_ENUM_FILTER_CALLBACK",1)])
env.Append(CPPPATH=[str(root/"private_include")])
env.BuildSources("$BUILD_DIR/usb-filter",str(root),src_filter=["+<usb_host.c>","+<enum.c>"])
