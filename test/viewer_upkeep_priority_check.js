#!/usr/bin/env node
// Actual viewer DOM/menu/handler check. No viewer server or engine process is started.
const fs = require('fs');
const path = require('path');
const assert = require('assert/strict');
const { JSDOM } = require('jsdom');
const arg = (name, fallback) => {
  const value = process.argv.find(v => v.startsWith('--'+name+'='));
  return value ? value.slice(name.length+3) : fallback;
};
const root = path.resolve(arg('root',path.join(__dirname,'..')));
const play = path.join(root,'tools','play');
let html = fs.readFileSync(arg('html',path.join(play,'index.html')),'utf8');
const linebuild = fs.readFileSync(path.join(play,'linebuild.js'),'utf8');
const api = +(html.match(/const CLIENT_API\s*=\s*(\d+)/)||[])[1];
html = html.replace('<script src="/linebuild.js"></script>','<script>\n'+linebuild+'\n</script>');
const dom = new JSDOM(html,{
  url:'http://localhost/',runScripts:'dangerously',
  beforeParse(window){
    window.fetch=async()=>({ok:true,json:async()=>({decks:[],binExists:true,serverApi:api})});
  }
});
const win=dom.window;
async function main() {
// Let the real startup's mocked fetch finish before closing its document.
await new Promise(resolve=>win.setTimeout(resolve,0));
try {
  const expose=win.document.createElement('script');
  expose.textContent='window.__upkeepTypes=SUBDECISIONS;';
  win.document.body.appendChild(expose);
  assert(win.__upkeepTypes.includes('upkeep_priority'));
  const answers=[];
  win.pushChoice=(decision,index,label)=>answers.push({index,label});
  const d={type:'upkeep_priority',decision_index:17,turn:3,stack_size:2,options:[
    {index:0,kind:'pass',name:'',label:'Pass — resolve Triple Triad'},
    {index:1,kind:'spell',name:'Lightning Bolt',exile_card_number:100007,label:'Cast Lightning Bolt (from exile #100007)'},
    {index:2,kind:'spell',name:'Lightning Bolt',exile_card_number:110007,label:'Cast Lightning Bolt (from exile #110007)'},
    {index:3,kind:'spell',name:'Worldly Tutor',free_source_number:51,label:'Cast Worldly Tutor (One with the Multiverse #51)'},
    {index:4,kind:'activation',name:'Arbor Elf',label:'Untap Forest #22'},
    {index:5,kind:'land_search',name:'Breeding Pool',label:'Find Breeding Pool — enter tapped'},
    {index:6,kind:'land_search',name:'Breeding Pool',label:'Find Breeding Pool — pay 2 life, enter untapped'},
    {index:7,kind:'mana',name:'Forest',label:'Tap Forest #22 for green + blue from Aura'},
    {index:8,kind:'miracle',name:'Temporal Mastery',label:'Decline miracle: <b>Temporal Mastery</b>'}
  ]};
  win.renderDecisionPanel(d,'upkeep_priority');
  const panel=win.document.getElementById('decpanel');
  const buttons=[...panel.querySelectorAll('button[data-upkeep]')];
  assert.equal(buttons.length,d.options.length);
  assert.equal(panel.className,'show modal');
  assert(panel.textContent.includes('#100007') && panel.textContent.includes('#110007'));
  assert(panel.textContent.includes('One with the Multiverse #51'));
  assert.equal(panel.querySelectorAll('b').length,0); // labels are text, never injected markup
  for(const index of [0,2,3,4,6,7,8]) panel.querySelector('[data-upkeep="'+index+'"]').click();
  assert.deepEqual(answers.map(v=>v.index),[0,2,3,4,6,7,8]);
  assert.equal(answers[0].label,d.options[0].label);
  win.commitUpkeepPriority(d,991);
  assert.equal(answers.length,7); // stale/unknown selection cannot select another option
  console.log('upkeep priority DOM: 9 exact options; pass/source/untap/shock/mana/miracle handlers PASS');
  for(const [window,title,finish] of [['cleanup','Cleanup','another cleanup'],['main','Main phase','continue your main phase'],['attack','Declare attackers','continue combat']]){
    const segment={...d,priority_window:window,stack_size:0};
    win.renderDecisionPanel(segment,'upkeep_priority');
    assert(panel.querySelector('h3').textContent.startsWith(title));
    if(window==='main') {
      assert(panel.classList.contains('prompt') && !panel.classList.contains('modal'));
      assert(panel.textContent.includes('Main phase response plan'));
      assert(panel.querySelector('[data-upkeep-stage="0"]'));
      continue; // Main priority's board handlers and auto-passes have their own client check.
    }
    assert(panel.textContent.includes(finish));
    assert.equal(panel.querySelectorAll('button[data-upkeep]').length,9);
    panel.querySelector('[data-upkeep="0"]').click();
    assert.equal(answers.at(-1).index,0);
  }
  console.log('priority DOM: cleanup repeat and main-phase labels retain exact choice handlers PASS');
  const triggers={...d,priority_window:'attack',stack_size:0,options:[
    {index:0,kind:'attack_trigger',name:'Emrakul, the Aeons Torn',card_number:110007,defender_head:2,trigger_count:6,
      label:'Put on top: Emrakul #110007 — defending head sacrifices 6 (head 2) <b>literal</b>'},
    {index:1,kind:'attack_trigger',name:'Ulamog, the Ceaseless Hunger',card_number:100009,defender_head:1,trigger_count:20,
      label:'Put on top: Ulamog #100009 — defending head exiles top 20 (head 1)'}
  ]};
  win.renderDecisionPanel(triggers,'upkeep_priority');
  assert.equal(panel.querySelector('h3').textContent,'Order attack triggers');
  assert(!panel.textContent.includes('Pass to continue combat'));
  assert(panel.textContent.includes('#110007') && panel.textContent.includes('head 2'));
  assert.equal(panel.querySelectorAll('b').length,0);
  assert.equal(panel.querySelectorAll('[data-upkeep]').length,2);
  panel.querySelector('[data-upkeep="1"]').click();
  assert.equal(answers.at(-1).index,1); assert.equal(answers.at(-1).label,triggers.options[1].label);
  const answered=answers.length; win.commitUpkeepPriority(triggers,91); assert.equal(answers.length,answered);
  console.log('attack priority DOM: physical trigger order choices and response handlers PASS');
  assert(win.__upkeepTypes.includes('attack_defender'));
  const defender={type:'attack_defender',decision_index:18,turn:3,attacker_number:110007,options:[
    {index:0,defender_head:1,name:'Ulamog, the Ceaseless Hunger',label:'Ulamog #110007 attacks opponent head 1'},
    {index:1,defender_head:2,name:'Ulamog, the Ceaseless Hunger',label:'Ulamog #110007 attacks opponent head 2 <b>literal</b>'}
  ]};
  win.renderDecisionPanel(defender,'attack_defender');
  assert.equal(panel.className,'show modal');
  assert.equal(panel.querySelectorAll('button[data-defender]').length,2);
  assert(panel.textContent.includes('#110007') && panel.textContent.includes('head 2'));
  assert.equal(panel.querySelectorAll('b').length,0);
  panel.querySelector('[data-defender="1"]').click();
  assert.equal(answers.at(-1).index,1); assert.equal(answers.at(-1).label,defender.options[1].label);
  const prior=answers.length; win.commitAttackDefender(defender,91); assert.equal(answers.length,prior);
  console.log('combat defender DOM: exact physical attacker/head choice, escaping and stale-index rejection PASS');

} finally { win.close(); }
}
main().catch(error=>{ console.error(error); process.exitCode=1; });
