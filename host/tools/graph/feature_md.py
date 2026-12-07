import json,sys,os,collections
p=sys.argv[1] if len(sys.argv)>1 else '/downloads/cpg-dump/features.json'
out=sys.argv[2] if len(sys.argv)>2 else os.path.join(os.path.dirname(p),'FEATURES.md')
d=json.load(open(p))
def fmt(dd,skip=()):
    return ', '.join(f'{k} ({v})' for k,v in sorted(dd.items(),key=lambda kv:(kv[1],kv[0])) if k not in skip) or '-'
rows=[]
for fid,v in sorted(d.items(),key=lambda kv:-len(kv[1]['files'])):
    rows.append('| {} | `{}` | {} | {} | {} | {} | {} |'.format(
        v['name'],v['own'].replace('components/qareen/src/apps/',''),len(v['files']),v['funcs'],
        fmt(v['module_depth']),fmt(v['resources']),', '.join(v['screens']) or '-'))
rev=collections.defaultdict(dict)
for fid,v in d.items():
    for m,dep in v['module_depth'].items(): rev[m][v['name']]=dep
rrows=[]
for m,fs in sorted(rev.items(),key=lambda kv:(-len(kv[1]),min(kv[1].values()),kv[0])):
    rrows.append('| `{}` | {} | {} | {} |'.format(m,len(fs),min(fs.values()),
        ', '.join(f'{n} ({x})' for n,x in sorted(fs.items(),key=lambda kv:(kv[1],kv[0])))))
widest=max(d.items(),key=lambda kv:len(kv[1]['files']))
danger=sorted(rev.items(),key=lambda kv:(-len(kv[1]),min(kv[1].values())))[:3]
txt=['# Qareen feature map (HEAD 9702913)','',
 'Derived from the Joern CPG, not from the docs: seeds are every function defined in each app file plus its `hb_app_<id>_register`, expanded over resolved call edges to depth 6. Module = `dir/file.c`; the number in brackets is the shallowest call depth at which the feature reaches it (0 = the app file itself).','',
 '## Features','',
 '| Feature | app file | files reached | functions | modules reached (depth) | resources (depth) | UI builders reached (depth <=2) |',
 '|---|---|---|---|---|---|---|']+rows+['',
 '## Modules, ranked by how many features depend on them','',
 '| Module | features | min depth | features (depth) |','|---|---|---|---|']+rrows+['',
 '## The two answers','',
 f'- **Widest reach: {widest[1]["name"]}** - {len(widest[1]["files"])} files, {widest[1]["funcs"]} functions, resources: {fmt(widest[1]["resources"])}.',
 '- **Most dangerous module:** '+' ; '.join(f'`{m}` - {len(fs)} features, shallowest depth {min(fs.values())}' for m,fs in danger)+'.','',
 'Regenerate: `bash build_feature_map.sh <qareen-tarball>` (unpack -> Joern CPG -> dumps -> graphify -> feature_map.py -> feature-layer.json -> FEATURES.md).']
open(out,'w').write('\n'.join(txt)+'\n')
print('\n'.join(txt[:6]))
print('wrote',out,len(rows),'features',len(rrows),'modules')
