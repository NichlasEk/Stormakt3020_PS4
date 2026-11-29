#!/usr/bin/env python3
"""Build Stormakt 3020 with the local .NET WASI pack and OpenOrbis."""
import concurrent.futures
import os
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import struct
import xml.etree.ElementTree as ET

project = Path(__file__).resolve().parents[1]
build = Path(os.environ.get("STORMAKT_BUILD", project / "build")).resolve()
sdk = Path(os.environ.get("OO_PS4_TOOLCHAIN", "/opt/openorbis/OpenOrbis/PS4Toolchain"))
os.environ["OO_PS4_TOOLCHAIN"]=str(sdk)
runtime = Path(os.environ.get("STORMAKT_RUNTIME", "/usr/share/dotnet/packs/Microsoft.NETCore.App.Runtime.Mono.wasi-wasm/8.0.25/runtimes/wasi-wasm"))
w2 = Path(os.environ.get("W2C2_SOURCE", project / "deps/w2c2"))
revision = "bc3fd9ac23ea176555e2530503fffed13de48228"
gen = build / "native"
pkg = build / "app0"
dist = project / "dist"
tools = sdk / "bin/linux"
content = "IV0000-STMK03020_00-STORMAKT30200001"
def run(*args, cwd=project):
    subprocess.run(list(map(str,args)), cwd=cwd, check=True)
for d in [gen, pkg/"managed", pkg/"sce_sys/about", dist]:
    d.mkdir(parents=True,exist_ok=True)
os.environ.setdefault("DOTNET_CLI_HOME",str(build/"dotnet-home"))
os.environ.setdefault("DOTNET_BUNDLE_EXTRACT_BASE_DIR",str(build/"pkgtool-cache"))
if not w2.exists():
    w2.parent.mkdir(parents=True,exist_ok=True)
    run("git","clone","https://github.com/turbolent/w2c2.git",w2)
    run("git","checkout","--detach",revision,cwd=w2)
if subprocess.check_output(["git","-C",w2,"rev-parse","HEAD"],text=True).strip()!=revision:
    sys.exit("Unexpected w2c2 revision")
run("cmake","-S",w2,"-B",build/"w2build","-DCMAKE_BUILD_TYPE=Release")
run("cmake","--build",build/"w2build","--target","w2c2","-j4")
runtime_digest=hashlib.sha256((runtime/"native/dotnet.wasm").read_bytes()).hexdigest()+revision
stamp=gen/"runtime.version"
if not stamp.exists() or stamp.read_text()!=runtime_digest:
    run(build/"w2build/w2c2/w2c2","-f","150",runtime/"native/dotnet.wasm","runtime.c",cwd=gen)
    stamp.write_text(runtime_digest)
run("dotnet","build","game","-c","Release","-p:UseAppHost=false","-p:DisableTransitiveFrameworkReferenceDownloads=true","-p:NuGetAudit=false","--disable-build-servers")
stack = Path(os.environ.get("STORMAKT_VULKAN_STACK", Path.home()/"Doom3-Ps4/build/native"))
flags=["clang","-I"+str(stack/"Vulkan-Headers/include"),"-I"+str(stack/"opengnm/include"),"--target=x86_64-pc-freebsd12-elf","--sysroot="+str(sdk),"-isystem",sdk/"include","-I"+str(w2/"w2c2"),"-I"+str(w2/"wasi"),"-I"+str(gen),"-fPIC","-O1","-ffunction-sections","-DSTORMAKT_PS4"]
def compile_one(src):
    extra=[]
    if src.name=="wasi.c":
        extra=["-include",project/"native/ps4-wasi.h","-DHAS_TIMESPEC=1","-DHAS_SYSTIME=1","-DHAS_UNISTD=1","-DHAS_STRNDUP=1","-DHAS_FCNTL=1","-DHAS_REALPATH=1"]
    obj=gen/(src.stem+".o")
    if src.parent==gen and obj.exists() and obj.stat().st_mtime>max(src.stat().st_mtime,(gen/"runtime.h").stat().st_mtime): return obj
    run(*flags,*extra,"-c",src,"-o",obj)
    return obj
sources=[*sorted(gen.glob("*.c")),w2/"wasi/wasi.c",project/"native/host.c",project/"native/sound.c",project/"native/video.c"]
with concurrent.futures.ThreadPoolExecutor(6) as pool:
    objs=list(pool.map(compile_one,sources))
run("ld.lld","-m","elf_x86_64","-pie","-z","max-page-size=0x4000","-T",project/"native/link.x","--gc-sections","--eh-frame-hdr","-L"+str(sdk/"lib"),sdk/"lib/crt1.o",*objs,
    "--wrap=i22_wasiX5FsnapshotX5Fpreview17_fdX5Fread","--wrap=i22_wasiX5FsnapshotX5Fpreview18_fdX5Fwrite",
    "--wrap=malloc","--wrap=calloc","--wrap=realloc","--wrap=free","--wrap=sceGnmVideoOutSubmitFlipAndWait",
    "--start-group",stack/"vulkan-ps4/libvulkan_ps4.a",stack/"opengnm/libopengnm.a",stack/"libpsbc-private.a",
    "-lc","-lm","-lkernel","-lc++","-lc++abi","-lunwind","-lSceGnmDriver","--end-group","-lSceUserService","-lSceVideoOut","-lSceAudioOut","-lScePad","-lSceSysmodule","-o",gen/"stormakt.elf")
# Older SDK converters can emit a duplicate writable PT_LOAD for this GPU executable.
fself_rev="f2da6229684ce320f673c06fceac9c218f621788"
fself_source=build/"create-fself-source"
if not fself_source.exists():
    run("git","clone","https://github.com/OpenOrbis/create-fself.git",fself_source)
    run("git","checkout","--detach",fself_rev,cwd=fself_source)
if subprocess.check_output(["git","-C",fself_source,"rev-parse","HEAD"],text=True).strip()!=fself_rev:
    sys.exit("Unexpected create-fself revision")
cmd_dir=fself_source/"cmd/create-fself"
# The pinned Go module uses Windows separators for two local dependencies.
modfile=build/"create-fself.mod"
modfile.write_text((cmd_dir/"go.mod").read_text().replace(chr(92),"/").replace("//","/"))
fself=build/"create-fself"
run("go","build","-modfile",modfile,"-o",fself,".",cwd=cmd_dir)
run(fself,"-in",gen/"stormakt.elf","-out",gen/"stormakt.oelf","--eboot",pkg/"eboot.bin","--paid","0x3800000000000011")
with (gen/"stormakt.oelf").open("rb") as elf:
    header=elf.read(64)
    elf.seek(struct.unpack_from("<Q",header,32)[0])
    entry_size,count=struct.unpack_from("<HH",header,54)
    spans=[]
    for _ in range(count):
        kind,_,_,address,_,_,size,_=struct.unpack_from("<II6Q",elf.read(entry_size))
        if kind in (1,0x61000010) and size:
            spans.append((address,address+size))
    spans.sort()
    if any(left[1]>right[0] for left,right in zip(spans,spans[1:])):
        sys.exit("Overlapping executable load segments")
if os.environ.get("STORMAKT_EBOOT_ONLY"): sys.exit(0)
for source in [*runtime.glob("lib/net8.0/*.dll"),runtime/"native/System.Private.CoreLib.dll",project/"game/bin/Release/net8.0/Stormakt.dll"]:
    shutil.copy2(source,pkg/"managed"/source.name)
for a in (project/"assets/stormakt3020").rglob("*"):
    if a.suffix not in (".wav",".wfsa",".opus"): continue
    target=pkg/a.relative_to(project)
    target.parent.mkdir(parents=True,exist_ok=True)
    if a.suffix==".opus":
        target=target.with_suffix(".wav")
        if not target.exists() or target.stat().st_mtime<a.stat().st_mtime:
            run("ffmpeg","-nostdin","-v","error","-y","-i",a,"-ar","48000","-ac","2","-c:a","pcm_s16le",target)
    else: shutil.copy2(a,target)
(pkg/"sce_module").mkdir(exist_ok=True)
for module in ("libc.prx","libSceFios2.prx"):
    shutil.copy2(sdk/"samples/graphics/sce_module"/module,pkg/"sce_module"/module)
shutil.copy2(sdk/"samples/SDL2/sce_sys/about/right.sprx",pkg/"sce_sys/about/right.sprx")
run("magick",project/"assets/stormakt-cover.png","-resize","512x512","-strip","-alpha","remove","PNG24:"+str(pkg/"sce_sys/icon0.png"))
tool=tools/"PkgTool.Core"
sfo=pkg/"sce_sys/param.sfo"
if sfo.exists(): sfo.unlink()
run(tool,"sfo_new",sfo)
for key,kind,length,value in [
    ("APP_TYPE","Integer",4,1),("APP_VER","Utf8",8,"0.07"),("ATTRIBUTE","Integer",4,0),
    ("CATEGORY","Utf8",4,"gd"),("CONTENT_ID","Utf8",48,content),("DOWNLOAD_DATA_SIZE","Integer",4,0),
    ("SYSTEM_VER","Integer",4,0),("TITLE","Utf8",128,"Stormakt 3020"),("TITLE_ID","Utf8",12,"STMK03020"),("VERSION","Utf8",8,"0.07")]:
    run(tool,"sfo_setentry",sfo,key,"--type",kind,"--maxsize",length,"--value",value)
shutil.copytree(project/"licenses",pkg/"licenses",dirs_exist_ok=True)
files=sorted(str(p.relative_to(pkg)) for p in pkg.rglob("*") if p.is_file() and p.name!="project.gp4")
run(tools/"create-gp4","-out","project.gp4","--content-id="+content,"--files"," ".join(files),cwd=pkg)
tree=ET.parse(pkg/"project.gp4")
rootdir=tree.getroot().find("rootdir")
rootdir.clear()
for filename in files:
    node=rootdir
    for folder in Path(filename).parts[:-1]:
        child=next((c for c in node if c.get("targ_name")==folder),None)
        if child is None: child=ET.SubElement(node,"dir",targ_name=folder)
        node=child
tree.write(pkg/"project.gp4",encoding="utf-8",xml_declaration=True)
run(tool,"pkg_build","project.gp4",dist,cwd=pkg)
run(tool,"pkg_validate",dist/(content+".pkg"))
os.replace(dist/(content+".pkg"),dist/"Stormakt3020-PS4-0.07.pkg")
