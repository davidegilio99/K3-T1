// Copia di worker/shared.js del repository parvis: se cambiano i conti lì, va ricopiata qui.
// GENERATO da source/build.py a partire da source/app.html: non modificare a mano.
// Stessi calcoli dell'app; S sono i dati dell'utente, NOW() la data di adesso (ora italiana).
export function parvisEngine(S, NOW){
const MONTHS = ['gennaio','febbraio','marzo','aprile','maggio','giugno','luglio','agosto','settembre','ottobre','novembre','dicembre'];
const MON = ['gen','feb','mar','apr','mag','giu','lug','ago','set','ott','nov','dic'];
const pad = n=>String(n).padStart(2,'0');
const ymd = d=>`${d.getFullYear()}-${pad(d.getMonth()+1)}-${pad(d.getDate())}`;
const parseYmd = s=>{const [y,m,d]=s.split('-').map(Number);return new Date(y,m-1,d)};
const today = ()=>{const d=NOW();d.setHours(0,0,0,0);return d};
const addDays=(d,n)=>{const x=new Date(d);x.setDate(x.getDate()+n);return x};
const dim = (y,m)=>new Date(y,m+1,0).getDate();
const save = ()=>{};
let LM=null;
/*@worker:start – da qui fino a @worker:end il codice viene copiato anche nel Worker (worker/shared.js) per le risposte a Even AI: niente DOM qui dentro */
const catById = id=>S.cats.find(c=>c.id===id);
const GHOST = {id:'_none', name:'Categoria eliminata', kind:'variable', amount:0, icon:'package', color:'#8b9099'};
const catOf = id=>catById(id)||GHOST;
const spendCats = ()=>S.cats.filter(c=>c.kind==='variable'||c.kind==='fun');

/* ---------------- buoni pasto ----------------
   Portafoglio a parte: le entrate "Buoni pasto" non sono entrate normali.
   Una spesa può usare n buoni (t.meal) da t.mealV € l'uno: nei conti del mese conta solo il resto (cashOf). */
const mealV = ()=>(+S.settings.mealValue>0?+S.settings.mealValue:10);
const r2 = v=>Math.round(v*100)/100;
const isMealIn = t=>t.type==='in'&&t.kind==='meal';
const mealEur = t=>t.type==='out'&&t.meal?r2(t.meal*(+t.mealV||mealV())):0;
const cashOf = t=>t.type==='out'?Math.max(0,r2(t.amount-mealEur(t))):t.amount;
const inName = k=>k==='salary'?'Stipendio':(k==='meal'?'Buoni pasto':'Entrata straordinaria');
const inIcon = k=>k==='salary'?'banknote':(k==='meal'?'ticket':'zap');
const buoni = n=>n===1?'1 buono':`${n} buoni`;
function mealBal(skipId,upTo){ let n=+S.settings.mealStart||0; for(const t of S.tx){ if(t.id===skipId||(upTo&&t.date>upTo)) continue; if(isMealIn(t)) n+=+t.count||0; else if(t.type==='out'&&t.meal) n-=t.meal; } return n; }
function mealIn(p){ let rec=0,used=0; for(const t of S.tx){ if(t.date<p.key||t.date>p.endKey) continue; if(isMealIn(t)) rec+=+t.count||0; else if(t.type==='out'&&t.meal) used+=t.meal; } return {rec,used}; }
// regola: si usano solo buoni interi (10 € l'uno) → 19 € = 1 buono + 9 €; col + si può coprire tutto (senza resto)
const mealAuto = (amt,bal)=>Math.max(0,Math.min(bal,Math.floor(amt/mealV()+1e-9)));
const mealMax = (amt,bal)=>Math.max(0,Math.min(bal,amt>0?Math.ceil(amt/mealV()-1e-9):bal));
const mealOn = ()=>S.settings.mealOn!==false;
const widgetOn = id=>id!=='meal'||mealOn();
/* ---------------- spese eccezionali ----------------
   Una spesa eccezionale (t.exc) non pesa sugli sfizi del mese: resta "da recuperare".
   Si recupera con le entrate straordinarie (automaticamente, appena arrivano) e con gli sfizi non spesi a fine mese
   (che allora non diventano risparmio extra). Le spese si chiudono in ordine di data. */
function excLedger(){
  if(LM!==null) return LM;
  const ex=S.tx.filter(t=>t.type==='out'&&t.exc).sort((a,b)=>a.date.localeCompare(b.date)||(a.ts||0)-(b.ts||0));
  if(!ex.length){ LM=false; queueMicrotask(()=>{LM=null;}); return LM; }
  const items=ex.map(t=>({t,amt:cashOf(t),got:0}));
  const pay=(v,upTo)=>{ let left=r2(v); for(const i of items){ if(i.t.date>upTo) break; const need=r2(i.amt-i.got); if(need<=0) continue; const u=Math.min(need,left); i.got=r2(i.got+u); left=r2(left-u); if(left<=0) break; } return r2(v-left); };
  const ins=S.tx.filter(t=>t.type==='in'&&t.kind==='extra').sort((a,b)=>a.date.localeCompare(b.date));
  const cur=curPeriod(), per={}; let p=periodOf(parseYmd(ex[0].date)), prevRes=0, g=0;
  while(p.key<=cur.key&&g++<600){
    const recPrev=prevRes>0?pay(prevRes,ymd(addDays(p.start,-1))):0;
    let recExtra=0; for(const t of ins) if(t.date>=p.key&&t.date<=p.endKey) recExtra=r2(recExtra+pay(t.amount,t.date));
    per[p.key]={recExtra,recPrev};
    prevRes=p.key<cur.key?calc(p,true,recExtra).residuo:0;
    p=nextPeriod(p);
  }
  const owe=r2(items.reduce((a,i)=>a+i.amt-i.got,0));
  // stima: quanto si riesce a recuperare in media in un mese (straordinarie + sfizi non spesi), sugli ultimi 6 mesi chiusi
  const caps=[]; let q=prevPeriod(cur);
  for(let i=0;i<6&&S.settings.startKey&&q.key>=S.settings.startKey;i++){ const rx=(per[q.key]||{}).recExtra||0; caps.push(rx+Math.max(0,calc(q,true,rx).residuo)); q=prevPeriod(q); }
  const avg=caps.length?caps.reduce((a,b)=>a+b,0)/caps.length:null;
  LM={items,per,owe,avg,months:owe>0&&avg>0?Math.ceil(owe/avg-1e-9):null};
  queueMicrotask(()=>{LM=null;});
  return LM;
}
function excShow(){ const ch=S.settings.place.exc==='off'&&!S.settings.excShown; if(ch) S.settings.place.exc='home'; S.settings.excShown=true; return ch; }
function mealShow(){ const ch=S.settings.place.meal==='off'&&!S.settings.mealShown; if(ch) S.settings.place.meal='home'; S.settings.mealShown=true; return ch; }

/* ---------------- periods ---------------- */
function payDate(y,m){
  if(S.settings.periodMode==='calendar') return new Date(y,m,1);
  const d=new Date(y,m,Math.min(S.settings.payday||1,dim(y,m)));
  if(S.settings.weekend==='before'){ if(d.getDay()===6) d.setDate(d.getDate()-1); else if(d.getDay()===0) d.setDate(d.getDate()-2); }
  return d;
}
function periodOf(date){
  let y=date.getFullYear(), m=date.getMonth();
  let s=payDate(y,m);
  if(date<s){ m--; if(m<0){m=11;y--;} s=payDate(y,m); }
  let ny=y, nm=m+1; if(nm>11){nm=0;ny++;}
  const next=payDate(ny,nm), end=addDays(next,-1);
  const mid=addDays(s,14);
  return {key:ymd(s), start:s, end, endKey:ymd(end), next, lm:mid.getMonth(), ly:mid.getFullYear()};
}
const nextPeriod = p=>periodOf(p.next);
const prevPeriod = p=>periodOf(addDays(p.start,-1));
const labelOf = p=>`${MONTHS[p.lm]} ${p.ly}`;
const rangeLabel = p=>`${p.start.getDate()} ${MON[p.start.getMonth()]} – ${p.end.getDate()} ${MON[p.end.getMonth()]}`;
const curPeriod = ()=>periodOf(today());
function ensureStart(){ if(!S.settings.startKey){ S.settings.startKey=curPeriod().key; save(); } }
const daysUntil = d=>Math.round((d-today())/864e5);

/* ---------------- calculations ---------------- */
function calc(p,noCarry,rec){
  const k1=p.key, k2=p.endKey;
  const L=rec===undefined?excLedger():null, info=rec!==undefined?{recExtra:rec,recPrev:0}:((L&&L.per[p.key])||{recExtra:0,recPrev:0});
  const recExtra=info.recExtra||0; let excSpent=0;
  const txs=S.tx.filter(t=>t.date>=k1&&t.date<=k2);
  const spent={}; let salTx=0, hasSal=false, extra=0;
  for(const t of txs){
    if(t.type==='in'){ if(t.kind==='meal') continue; if(t.kind==='salary'){salTx+=t.amount;hasSal=true;} else extra+=t.amount; }
    else if(t.exc) excSpent+=cashOf(t);
    else spent[t.cat]=(spent[t.cat]||0)+cashOf(t);
  }
  const salary=hasSal?salTx:(+S.settings.salary||0);
  let savings=0, fixed=0, varSpent=0, fun=0;
  const known=new Set();
  for(const c of S.cats){
    known.add(c.id);
    const s=spent[c.id]||0;
    if(c.kind==='savings') savings+=(+c.amount||0)+s;
    else if(c.kind==='fixed') fixed+=Math.max(+c.amount||0,s);
    else if(c.kind==='variable') varSpent+=s;
    else if(c.kind==='fun') fun+=s;
  }
  for(const id in spent) if(!known.has(id)) varSpent+=spent[id];
  const income=salary+extra;
  // Disponibile per sfizi = entrate − tutte le uscite (fisse, risparmio, variabili). Il residuo è l'avanzo del mese.
  // le entrate straordinarie usate per recuperare le spese eccezionali non aumentano gli sfizi
  const budgetFun=income-recExtra-savings-fixed-varSpent;
  const out=fixed+varSpent+fun+excSpent;
  // Gli sfizi non usati nel mese precedente diventano risparmio extra di questo mese
  let extraSav=0, prevLabel=null;
  if(!noCarry&&S.settings.startKey){
    const pp=prevPeriod(p);
    if(pp.key>=S.settings.startKey){ const r=S.reports.find(x=>x.key===pp.key); const res=r?r.c.residuo:calc(pp,true).residuo; extraSav=Math.max(0,r2((res||0)-(info.recPrev||0))); prevLabel=labelOf(pp); }
  }
  // Sfizi oltre il disponibile: la differenza si toglie da quanto messo da parte (prima dal risparmio del mese, poi dall'extra)
  const short=Math.max(0,r2(fun-budgetFun));
  const cutS=Math.min(Math.max(0,savings),short), cutX=Math.min(extraSav,short-cutS), savCut=r2(cutS+cutX);
  return {txs, spent, salary, extra, income, savings:savings-cutS, savPlan:savings, savCut, fixed, varSpent, fun, budgetFun,
    residuo:r2(budgetFun-fun+savCut), out, saldo:income-out, avanzo:income-out-(savings-cutS), extraSav:extraSav-cutX, prevLabel, salConfirmed:hasSal, excSpent, recExtra, recPrev:info.recPrev||0};
}
function snapshot(p){
  const c=calc(p);
  return {key:p.key, start:p.key, end:p.endKey, label:labelOf(p), range:rangeLabel(p), createdAt:Date.now(),
    c:{salary:c.salary,extra:c.extra,income:c.income,savings:c.savings,savPlan:c.savPlan,savCut:c.savCut,fixed:c.fixed,varSpent:c.varSpent,fun:c.fun,budgetFun:c.budgetFun,residuo:c.residuo,out:c.out,saldo:c.saldo,avanzo:c.avanzo,extraSav:c.extraSav,prevLabel:c.prevLabel,excSpent:c.excSpent,recExtra:c.recExtra,recPrev:c.recPrev,owe:(excLedger()||{owe:0}).owe,
      meal:{...mealIn(p),left:mealBal(null,p.endKey),v:mealV()}},
    cats:S.cats.map(x=>({id:x.id,name:x.name,kind:x.kind,amount:+x.amount||0,color:x.color,spent:c.spent[x.id]||0})),
    tx:c.txs.slice().sort((a,b)=>a.date.localeCompare(b.date)).map(t=>({date:t.date,type:t.type,amount:t.amount,note:t.note||'',kind:t.kind||null,exc:!!t.exc,meal:t.meal||0,count:t.count||0,
      cat:t.type==='in'?inName(t.kind):catOf(t.cat).name}))};
}
function periodNumbers(p){ const r=S.reports.find(r=>r.key===p.key); return r?r.c:calc(p); }
function yearData(Y){
  const cur=curPeriod(); const months=Array.from({length:12},()=>null);
  let p=periodOf(new Date(Y,0,1)); if(p.ly<Y) p=nextPeriod(p);
  let guard=0;
  while(p.ly===Y && p.key<=cur.key && guard++<14){
    if(p.key>=S.settings.startKey || p.endKey>=S.settings.startKey){ const n=periodNumbers(p); months[p.lm]={p,n}; }
    p=nextPeriod(p);
  }
  const tot={income:0,out:0,savings:0,saldo:0};
  months.forEach(m=>{ if(m){ tot.income+=m.n.income; tot.out+=m.n.out; tot.savings+=m.n.savings+(m.n.extraSav||0); tot.saldo+=m.n.saldo; } });
  return {months, tot};
}

return {MONTHS, MON, today, addDays, parseYmd, ymd, catOf, cashOf, mealBal, mealIn, mealV, mealOn, excLedger,
  periodOf, curPeriod, prevPeriod, nextPeriod, labelOf, daysUntil, calc, yearData, inName};
}
