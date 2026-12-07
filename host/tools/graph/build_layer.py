import json,os,sys,subprocess
GV=os.environ.get('GV','')
if not GV or not os.access(GV,os.X_OK):
    sys.exit('MISSING: set GV to the graphify binary (graphify 0.9.110)')
root,dump=sys.argv[1],sys.argv[2]
feat=json.load(open(os.path.join(dump,'features.json')))
g=json.load(open(os.path.join(root,'graphify-out','graph.json')))
byfile={}
for n in g['nodes']:
    sf=n.get('source_file'); lab=n.get('label') or ''
    if sf and lab==os.path.basename(sf): byfile.setdefault(sf,n['id'])
nodes=[];links=[];miss=set()
for fid,v in feat.items():
    nid='feature_'+fid
    nodes.append({'id':nid,'label':'feature: '+v['name'],'file_type':'feature','_origin':'featuremap',
        'norm_label':'feature: '+v['name'].lower(),
        'metadata':{'type_path':'Feature','resources':v['resources'],'own':v['own'],'screens':v['screens']}})
    for path in v['files']:
        t=byfile.get(path)
        if t: links.append({'source':nid,'target':t,'relation':'uses','confidence':'EXTRACTED','confidence_score':1.0,
            '_origin':'featuremap','source_file':path,'weight':1.0,'context':'feature reach'})
        else: miss.add(path)
out=os.path.join(root,'graphify-out','feature-layer.json')
json.dump({'directed':True,'multigraph':True,'graph':{'name':'qareen-features'},'nodes':nodes,'links':links,'hyperedges':[]},open(out,'w'),indent=1)
print('layer: %d feature nodes, %d uses links, %d unmatched'%(len(nodes),len(links),len(miss)))
if miss: print('UNMATCHED:',sorted(miss)[:10])
subprocess.run([GV,'merge-graphs',os.path.join(root,'graphify-out','graph.json'),out,
                '--out',os.path.join(root,'graphify-out','merged.json')],check=True,stdout=subprocess.DEVNULL)
mp=os.path.join(root,'graphify-out','merged.json')
m=json.load(open(mp))
# merge-graphs prefixes every id with "<parent-dir>_<tree-dir>::", which bakes the checkout path into the
# artefact: the same tree in two different directories produced two different merged.json files. Normalise
# the prefix so the committed graph does not churn when the working directory is named differently.
import re as _re
fix=lambda s: _re.sub(r'^[^:]{1,80}::','qareen::',s) if isinstance(s,str) else s
_n=0
for n in m['nodes']:
    v=fix(n.get('id'))
    if v!=n.get('id'): n['id']=v; _n+=1
for l in m['links']:
    for k in ('source','target'):
        if k in l: l[k]=fix(l[k])
json.dump(m,open(mp,'w'),indent=1)
print('merged: %d nodes, %d edges (%d ids normalised to qareen::)'%(len(m['nodes']),len(m['links']),_n))
