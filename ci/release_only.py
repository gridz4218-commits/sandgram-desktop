# Makes tdesktop's prepare.py build only what a Release build of Sandgram links:
# no Debug Qt / tg_owt / tde2e, no debug info, build trash removed after each stage,
# clean stop (so the cache is saved) when time or disk space is running out.
import sys

path = sys.argv[1]
text = open(path, encoding='utf-8').read()

def swap(old, new, count=1):
    global text
    if text.count(old) != count:
        sys.exit('release_only: found %d of %d: %r' % (text.count(old), count, old[:90]))
    text = text.replace(old, new)

# Qt: release only, without debug info.
swap("    SET CONFIGURATIONS=-debug-and-release\n", "    SET CONFIGURATIONS=-release\n")
swap("        %ASSERTS% ^\n        -force-debug-info ^\n", "        %ASSERTS% ^\n")
swap("""    cmake --build . --config Debug
    cmake --install . --config Debug
    cmake --build .
    cmake --install .
""", """    cmake --build .
    cmake --install .
""")
# tde2e: the Debug tree is configured but not built.
swap("        ../..\n    cmake --build . --config Debug\nrelease:\n    cd ..\n", "        ../..\nrelease:\n    cd ..\n")
# tg_owt: Release only.
swap("""        -DTG_OWT_DAV1D_INCLUDE_PATH=$DAV1D_PATH
    cmake --build out --config Debug
release:
""", """        -DTG_OWT_DAV1D_INCLUDE_PATH=$DAV1D_PATH
release:
""")

swap("def runStages():\n", '''import time as _time
import shutil as _shutil
_started = _time.time()

def _free():
    return _shutil.disk_usage(libsDir).free / 1e9

def _guard():
    minutes = (_time.time() - _started) / 60
    print('SPACE %.1f GB free, %d min passed' % (_free(), minutes), flush=True)
    if minutes > 200 or _free() < 12:
        print('STOPPING BEFORE THIS STAGE, SAVING PROGRESS', flush=True)
        finish(1)

def _cleanup(stage):
    if not stage['name'].startswith(('qt_', 'tg_owt', 'tde2e', 'tg_angle')):
        return
    for root, dirs, files in os.walk(os.path.join(stage['directory'], stage['name'])):
        for name in files:
            if name.endswith(('.obj', '.pdb', '.ilk', '.pch')):
                try:
                    os.remove(os.path.join(root, name))
                except OSError:
                    pass
    print('CLEANED, %.1f GB free' % _free(), flush=True)

def runStages():
''')
swap("        clearCacheKey(stage)\n        print('BUILDING:')\n", "        _guard()\n        clearCacheKey(stage)\n        print('BUILDING:')\n")
swap("            finish(1)\n        writeCacheKey(stage)\n", "            print('SPACE %.1f GB free' % _free(), flush=True)\n            finish(1)\n        writeCacheKey(stage)\n        _cleanup(stage)\n")
open(path, 'w', encoding='utf-8', newline='\n').write(text)
print('release_only: ok')
