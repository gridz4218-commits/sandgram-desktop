# Lets a later run continue the previous build: sources keep the date of their
# last change, so a file is built again only if it is newer than its object.
# The date survives a failed build, a file that was not reached is not lost.
import hashlib, json, os, subprocess, sys, time

root = sys.argv[1]
OLD = 1577836800
saved = os.path.join(root, 'out', 'sand_manifest.json')
old = json.load(open(saved)) if os.path.exists(saved) else {}

def own_files():
    """Everything that Sandgram changes in the original sources."""
    result = set()
    for part in ('', 'Telegram/lib_ui'):
        text = subprocess.run(
            ['git', '-c', 'core.quotepath=off', '-C', os.path.join(root, part),
             'status', '--porcelain', '--untracked-files=all', '--ignore-submodules=all'],
            capture_output=True, encoding='utf-8', check=True).stdout
        for line in text.splitlines():
            result.add((part + '/' if part else '') + line[3:].strip('"'))
    return result

# Manifests without dates may hide files that a failed build has not reached.
legacy = own_files() if any(isinstance(v, str) for v in old.values()) else set()
new, changed, now = {}, 0, int(time.time())
for folder, dirs, files in os.walk(root):
    if folder == root:
        dirs[:] = [d for d in dirs if d != 'out']
    dirs[:] = [d for d in dirs if d != '.git']
    for name in files:
        path = os.path.join(folder, name)
        try:
            with open(path, 'rb') as f:
                digest = hashlib.md5(f.read()).hexdigest()
            key = os.path.relpath(path, root).replace('\\', '/')
            was = old.get(key)
            if not old:
                stamp = OLD
            elif isinstance(was, list) and was[0] == digest:
                stamp = was[1]
            elif was == digest and key not in legacy:
                stamp = OLD
            else:
                stamp = now
                changed += 1
            new[key] = [digest, stamp]
            os.utime(path, (stamp, stamp))
        except OSError as error:
            print('skip', path, error)
os.makedirs(os.path.dirname(saved), exist_ok=True)
json.dump(new, open(saved, 'w'))
print('stamp:', len(new), 'files,', changed, 'changed,', len(legacy), 'own,', 'continuing' if old else 'from scratch')
