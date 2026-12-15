#!/usr/bin/env python3
"""Stage the Hyper driver in the bundled FBNeo Windows source checkout."""
from pathlib import Path
import shutil

ROOT = Path(__file__).resolve().parent
FB = ROOT / "fbneo"
AOT = ROOT / "native_upper_rebuild/aot"
STAGED = ROOT / "windows_hyper_port"
TARGET = FB / "src/burn/drv/capcom/native_upper"
TARGET.mkdir(parents=True, exist_ok=True)

for name in ("board_state.hpp", "game_platform.hpp",
             "native_options.hpp", "native_qsound.hpp", "native_audio.hpp", "rom_catalog.hpp", "native_verification.hpp",
             "fbneo_machine_68k.hpp", "fbneo_machine_host.hpp", "native_stream.hpp"):
    shutil.copy2(STAGED / name, TARGET / name)
shutil.copy2(STAGED / "fbneo_machine_runtime.hpp", TARGET / "fbneo_machine.hpp")
shutil.copy2(STAGED / "board_config_hyper.hpp", TARGET / "board_config_hyper.hpp")
shutil.copytree(AOT / "platform", TARGET / "platform", dirs_exist_ok=True)
shutil.copy2(STAGED / "platform/native_video.hpp", TARGET / "platform/native_video.hpp")

driver = (STAGED / "fbneo_driver.cpp").read_text()
driver = driver.replace("Sfa3upnRom", "HsfanRom").replace("BurnDrvSfa3upn", "BurnDrvHsfan")
driver = driver.replace('"sfa3upn"', '"hsfan"')
driver = driver.replace("Street Fighter Alpha 3 Upper (USA, native reconstruction)",
                        "Hyper Street Fighter Alpha (Anthology USA, accelerated)")
driver = driver.replace("BDF_GAME_WORKING|", "")
driver = driver.replace("Upper native", "Hyper native")
driver = driver.replace('if((index>=313&&index<=346)||index==287||index==288||index==388||index==389)continue;',
                        'if(index!=208&&index!=209&&index!=545&&index!=546&&index!=547&&index!=548&&index!=549)continue;')
for name in ("game_platform.hpp", "native_qsound.hpp", "native_options.hpp", "rom_catalog.hpp", "native_verification.hpp"):
    driver = driver.replace('"'+name+'"', '"native_upper/'+name+'"')
assert 'BurnDrvHsfan' in driver and 'HsfanRomInfo' in driver
(FB / "src/burn/drv/capcom/d_hsfan.cpp").write_text(driver)

run = (STAGED / "run.cpp").read_text().replace('"sfa3upn"', '"hsfan"')
(FB / "src/burner/sdl/run.cpp").write_text(run)
for name in ("src/intf/video/sdl/vid_sdl2.cpp", "src/intf/audio/sdl/aud_sdl.cpp"):
    file = FB / name
    old = file.read_text()
    assert '"sfa3upn"' in old or '"hsfan"' in old
    file.write_text(old.replace('"sfa3upn"', '"hsfan"'))

listing = FB / "src/dep/generated/driverlist.h"
data = listing.read_text().replace("BurnDrvSfa3upn", "BurnDrvHsfan")
data = data.replace("sfa3upn", "hsfan").replace("d_sfa3upn.cpp", "d_hsfan.cpp")
listing.write_text(data)
for name in ("makefile.sdl2", "makefile.burn_rules"):
    file = FB / name
    old = file.read_text()
    assert "d_sfa3upn.o" in old or "d_hsfan.o" in old
    file.write_text(old.replace("d_sfa3upn.o", "d_hsfan.o"))
makefile = FB / "makefile.sdl2"
data = makefile.read_text().replace("$(AOT_ROOT)/windows_native08/upper_host.a", "../build/hyper_host.a")
data = data.replace("lib +=  -static-libgcc", "lib += ../build/hyper_host.a -static-libgcc")
data = data.replace("\t@$(MAKE) -f makefile.sdl2 -s", "\t@true")
makefile.write_text(data)

options = TARGET / "native_options.hpp"
data = options.read_text().replace("sfa3upn", "hsfan").replace("SFA3UNV1", "HSFANV01")
options.write_text(data)
print("Hyper FBNeo driver staged:", FB)
