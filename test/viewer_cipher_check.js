#!/usr/bin/env node
// Exercise the actual client prompt, reply handler, board markup and life delta.
const fs=require('fs'), path=require('path'), assert=require('assert/strict');
const {JSDOM}=require('jsdom');
const root=path.resolve(__dirname,'..'), play=path.join(root,'tools/play');
let html=fs.readFileSync(path.join(play,'index.html'),'utf8');
html=html.replace('<script src="/linebuild.js"></script>',
  '<script>\n'+fs.readFileSync(path.join(play,'linebuild.js'),'utf8')+'\n</script>');
const api=+(html.match(/const CLIENT_API\s*=\s*(\d+)/)||[])[1];
const dom=new JSDOM(html,{url:'http://localhost/',runScripts:'dangerously',beforeParse(w){
  w.fetch=async()=>({ok:true,json:async()=>({decks:[],binExists:true,serverApi:api})});
}});
(async()=>{
  const w=dom.window;
  await new Promise(r=>w.setTimeout(r,0));
  try {
    const expose=w.document.createElement('script'); expose.textContent='window.cipherState=S;';
    w.document.body.appendChild(expose);
    const s=w.cipherState, replies=[];
    w.pushChoice=(d,index,label)=>replies.push({index,label});
    // Same protocol as the user's real Last Thoughts encoding frames, with duplicate-name hosts.
    const d={type:'target',source:'Last Thoughts',loyalty:'encoded with Last Thoughts (no target = the card goes to the graveyard)',
      min_targets:0,max_targets:1,heuristic_default:1,
      legal_targets:[{kind:'permanent',index:2,label:'Invisible Stalker (yours)'},{kind:'permanent',index:5,label:'Invisible Stalker (yours)'}],
      options:[{index:0,targets:[]},{index:1,targets:[{kind:'permanent',index:2}]},{index:2,targets:[{kind:'permanent',index:5}]}]};
    s.boardSel=new w.Set();
    w.renderDecisionPanel(d,'target');
    const panel=w.document.getElementById('decpanel');
    assert(panel.textContent.includes('Encode Last Thoughts?'));
    assert(!panel.querySelector('#decconfirm').disabled);
    panel.querySelector('#decconfirm').click();
    assert.equal(replies.at(-1).index,0,'empty selection declines rather than taking AI host');
    s.boardSel=new w.Set(['m:5']);
    w.renderDecisionPanel(d,'target');
    assert.equal(panel.querySelector('#decconfirm').textContent,'Encode on selected creature');
    panel.querySelector('#decconfirm').click();
    assert.equal(replies.at(-1).index,2,'the physical host selection survives the handler');
    const ref=JSON.parse(fs.readFileSync(path.join(root,'references/Cipher/claude_s3_gi2.json'),'utf8'));
    s.decision=ref.decisions[23].decision;
    s.plan=[]; s.over=false;
    w.renderBoard();
    const host=w.document.querySelector('#board .base[data-num="23"]').parentElement;
    assert.equal(host.querySelector('.cipherbadge').textContent,'Encoded ×3');
    const encoded=[...host.querySelectorAll('.cipher-att')];
    assert.deepEqual(encoded.map(e=>e.querySelector('em').textContent),
      ['Encoded: Last Thoughts','Encoded: Hidden Strings','Encoded: Last Thoughts']);
    for(const card of encoded) {
      assert(card.querySelector('img').src.includes('named?exact='),'encoded card has card art');
      assert.equal(card.dataset.name,card.querySelector('em').textContent.slice('Encoded: '.length),'hover uses the encoded card');
      assert(card.title.includes('encoded on Invisible Stalker'));
      assert(!card.matches('[data-idx], [data-activate], [draggable]'),'exiled card is not a battlefield action');
    }
    const literal=w.document.createElement('div');
    literal.innerHTML=w.auraAttThumb({name:'<b>literal</b>',encoded:true,host:'<b>host</b>'},39,0);
    assert.equal(literal.querySelectorAll('b').length,0,'encoded names and host are escaped');
    assert(!w.bfThumb({name:'Invisible Stalker',idx:6,num:43,is_land:false}).includes('cipherbadge'));
    s.prev={type:'main_phase',me:{life:49},opponent:{life:20}};
    s.decision={type:'main_phase',me:{life:54},opponent:{life:20}};
    assert(w.computeDiff().some(e=>e.text==='you +5 life'));
    s.decision.me.life=4;
    assert(w.computeDiff().some(e=>e.text==='you −45 life'));
    console.log('Cipher client: encode/decline physical host, Seed 3 encoded card stacks/escaping and life deltas PASS');
  } finally { dom.window.close(); }
})().catch(e=>{console.error(e.stack);process.exitCode=1;});
