"""Small binary/ASCII STL consistency check with NumPy."""
import struct,re
from collections import defaultdict, Counter
import numpy as np

def verify_mesh(p):
    data=p.read_bytes()
    if len(data)>=84 and len(data)==84+50*struct.unpack_from('<I',data,80)[0]:
        n=struct.unpack_from('<I',data,80)[0]
        a=np.frombuffer(data,dtype=np.dtype([('f','<f4',(12,)),('attr','<u2')]),offset=84,count=n)['f'][:,3:].reshape(n,3,3).astype(float)
    else:
        vals=re.findall(rb'vertex\s+([-+.\deE]+)\s+([-+.\deE]+)\s+([-+.\deE]+)',data)
        a=np.array(vals,dtype=float).reshape(-1,3,3)
    e=Counter()
    w=Counter()
    ids={}
    adjacent=defaultdict(set)
    for tri in a.round(5):
        v=[ids.setdefault(tuple(x),len(ids)) for x in tri]
        if len(set(v))<3: raise AssertionError(f"{p}: degenerate facet")
        for i,j in zip(v,v[1:]+v[:1]):
            edge=tuple(sorted((i,j)));e[edge]+=1;w[edge]+=1 if i<j else -1
            adjacent[i].add(j);adjacent[j].add(i)
    vol=np.einsum('ij,ij->i',a[:,0],np.cross(a[:,1],a[:,2])).sum()/6
    seen={0};todo=[0]
    while todo:
        for i in adjacent[todo.pop()]:
            if i not in seen:seen.add(i);todo.append(i)
    bad=sum(v!=2 for v in e.values())
    winds=sum(v!=0 for v in w.values())
    if bad or winds or vol<=0 or len(seen)!=len(ids):
        raise AssertionError(f"{p}: not a solid mesh: non-2 edges {bad}, winding issues {winds}, volume {vol}, connected {len(seen)}/{len(ids)}")
    return {"zmin":a[:,:,2].min(),"volume":float(vol),"triangles":len(a)}
