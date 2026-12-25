# Lets a later run continue the previous build: sources get one old date,
# only the files that really changed since the saved build get the current one.
import hashlib, json, os, sys, time

root = sys.argv[1]
saved = os.path.join(root, 'out', 'sand_manifest.json')
old = json.load(open(saved)) if os.path.exists(saved) else {}
new, changed, now = {}, 0, time.time()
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
            new[key] = digest
            fresh = bool(old) and old.get(key) != digest
            changed += fresh
            stamp = now if fresh else 1577836800
            os.utime(path, (stamp, stamp))
        except OSError as error:
            print('skip', path, error)
os.makedirs(os.path.dirname(saved), exist_ok=True)
json.dump(new, open(saved, 'w'))
print('stamp:', len(new), 'files,', changed, 'changed,', 'continuing' if old else 'from scratch')
