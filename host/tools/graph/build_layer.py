import json,os,sys,subprocess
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
subprocess.run(['/tmp/gv/bin/graphify','merge-graphs',os.path.join(root,'graphify-out','graph.json'),out,
                '--out',os.path.join(root,'graphify-out','merged.json')],check=True,stdout=subprocess.DEVNULL)
m=json.load(open(os.path.join(root,'graphify-out','merged.json')))
print('merged: %d nodes, %d edges'%(len(m['nodes']),len(m['links'])))
