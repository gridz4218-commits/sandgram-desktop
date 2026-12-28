"""Opens the compiler of Visual Studio for the next steps of the build.

Own few lines instead of a third-party action, so nobody outside of this
project can change what is built. Usage: vc.py <sdk> <toolset>"""
import os
import re
import shutil
import subprocess
import sys


def main():
    sdk, toolset = sys.argv[1:3]
    if not re.fullmatch(r'[0-9.]+', sdk) or not re.fullmatch(r'[0-9.]+', toolset):
        raise SystemExit(f'vc: strange versions {sdk!r} {toolset!r}')
    where = os.path.join(os.environ['ProgramFiles(x86)'], 'Microsoft Visual Studio', 'Installer', 'vswhere.exe')
    studio = subprocess.run(
        [where, '-latest', '-products', '*', '-prerelease', '-property', 'installationPath'],
        check=True, capture_output=True, text=True).stdout.strip().splitlines()[0]
    script = os.path.join(studio, 'VC', 'Auxiliary', 'Build', 'vcvarsall.bat')
    mark = 'SAND_ENVIRONMENT'
    out = subprocess.run(
        f'cmd /d /s /c ""{script}" x64 {sdk} -vcvars_ver={toolset} && echo {mark}&& set"',
        capture_output=True, text=True, errors='replace').stdout
    said, found, listed = out.partition(mark)
    print(said.strip())
    if not found or '[ERROR' in said:
        raise SystemExit('vc: the compiler was not opened')
    was = {name.upper(): value for name, value in os.environ.items()}
    now = {}
    for line in listed.splitlines():
        name, sign, value = line.partition('=')
        if sign and name:
            now[name.upper()] = value
    if not shutil.which('cl.exe', path=now.get('PATH', '')):
        raise SystemExit('vc: no cl.exe')
    with open(os.environ['GITHUB_ENV'], 'a', encoding='utf-8') as f:
        for name, value in now.items():
            if was.get(name) == value or name == 'PROMPT':
                continue
            if name in ('PATH', 'INCLUDE', 'LIB', 'LIBPATH'):
                value = ';'.join(dict.fromkeys(filter(None, value.split(';'))))
            f.write(f'{name}<<SAND_END\n{value}\nSAND_END\n')
            print('set', name)


main()
