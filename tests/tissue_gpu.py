"""Exercise persistent tissue through native growth, mortality and compaction."""
import subprocess,csv,pathlib,math,sys
exe=sys.argv[1]; directory=pathlib.Path(sys.argv[2])
for seed in (17,42,91):
 trace=directory/f'tissue-seed-{seed}.csv'; state=directory/f'tissue-seed-{seed}-state.csv'
 r=subprocess.run([exe,'--headless','--preset','tissue','--particles','1024','--seed',str(seed),'--ticks','14400','--trace',str(trace),'--dump-state',str(state)],capture_output=True,text=True,timeout=180)
 if r.returncode==77: print(r.stderr);sys.exit(77)
 assert r.returncode==0, r.stdout+r.stderr
 rows=list(csv.DictReader(trace.open())); cells=list(csv.DictReader(state.open())); index={int(p['id']):p for p in cells}; assert len(index)==len(cells)
 for row in rows:
  assert all(math.isfinite(float(v)) for v in row.values())
  assert int(row['population'])==1024+int(row['births'])-int(row['deaths'])
  assert int(row['population'])<=4096
  assert int(row['population'])==sum(int(row[f'lineage_{i}']) for i in range(1,5))
 for cell in cells:
  assert 0<float(cell['biomass'])<=2.001 and 0<=float(cell['energy'])<=1
  if int(cell['generation']): assert int(cell['parent_id'])<int(cell['id'])
  for slot in range(8):
   other=int(cell[f'bond_{slot}'])
   if other==4294967295 or other not in index: continue
   q=index[other]; slots=[j for j in range(8) if int(q[f'bond_{j}'])==int(cell['id'])]
   assert len(slots)==1, (cell['id'],other,'nonreciprocal bond')
   assert abs(float(cell[f'rest_{slot}'])-float(q[f'rest_{slots[0]}']))<1e-5
 final=rows[-1]; print('seed',seed,{k:final[k] for k in ['population','births','deaths','genotypes','bond_edges','branch_points','mean_bond_strain','largest_body','biomass']},flush=True)
 assert int(final['births'])>0 and int(final['bond_edges'])>0 and int(final['branch_points'])>0
print('PASS: three-seed native tissue budgets, ancestry identities and persistent reciprocal graphs',flush=True)
# A developed default culture must contain real tissue, not merely an empty
# fast-rendering world. Wide grazers need local growth restraint and rootstock.
trace=directory/'tissue-developed.csv'
r=subprocess.run([exe,'--headless','--preset','tissue','--particles','8192','--ticks','36000','--trace',str(trace)],capture_output=True,text=True,timeout=180)
if r.returncode==77: print(r.stderr);sys.exit(77)
assert r.returncode==0,r.stdout+r.stderr
rows=list(csv.DictReader(trace.open())); final=rows[-1]
assert float(final['population'])>100 and float(final['bond_edges'])>100 and float(final['branch_points'])>25
assert sum(int(final[f'lineage_{i}'])>0 for i in range(1,5))>=3
assert float(final['activity'])>.4
late=[r for r in rows if float(r['seconds'])>=200]
assert float(final['births'])>float(late[0]['births']), 'directional growth stopped in the developed culture'
print('PASS: five-minute default tissue culture:',{k:final[k] for k in ['population','births','deaths','bond_edges','branch_points','activity']},flush=True)

trace=directory/'tissue-closed.csv'
r=subprocess.run([exe,'--headless','--preset','tissue','--particles','512','--ticks','12000','--no-feeding','--trace',str(trace)],capture_output=True,text=True,timeout=120)
if r.returncode==77: print(r.stderr);sys.exit(77)
assert r.returncode==0,r.stdout+r.stderr
rows=list(csv.DictReader(trace.open()))
def nutrients(row):
 return sum(float(row[k]) for k in ['field_fuel','field_plants','detritus','biomass'])+float(row['energy'])*float(row['population'])
assert all(float(row['injected'])==0 for row in rows)
assert all(nutrients(b)<=nutrients(a)+.02 for a,b in zip(rows,rows[1:])), 'root refuge or tissue growth created nutrient equivalents'
print('PASS: closed Tissue nutrient budget including protected roots and directional division',flush=True)
