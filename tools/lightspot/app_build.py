Import("env")
import sys

sys.path.insert(0, env.subst("$PROJECT_DIR") + "/tools/lightspot")
import deps

deps.fetch()
env.Append(CPPDEFINES=["LH_CAN_OTA_APP"] + [tuple(d.split("=")) for d in deps.DEFINES],
           CPPPATH=[str(deps.ECC), str(deps.TC / "include")],
           CCFLAGS=["-flto"], LINKFLAGS=["-flto"])
env.BuildSources("$BUILD_DIR/lh_crypto/ecc", str(deps.ECC), "+<uECC.c>")
env.BuildSources("$BUILD_DIR/lh_crypto/hash", str(deps.TC / "source"), "+<sha256.c> +<utils.c>")
