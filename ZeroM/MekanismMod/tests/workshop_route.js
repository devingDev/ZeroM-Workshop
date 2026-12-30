// Exercise the shipped, offline HTML itself, including its embedded icons.
// No browser installation, network connection or npm dependencies required.
const assert = require('node:assert/strict')
const fs = require('node:fs')
const path = require('node:path')
const vm = require('node:vm')

const root = path.resolve(__dirname, '../..')
const html = fs.readFileSync(process.argv[2] || path.join(root, 'docs/WORKSHOP_ROUTE.html'), 'utf8')
const elements = new Map()
function element() {
  return {
    children: [], checked: false, textContent: '', innerHTML: '',
    appendChild(item) { this.children.push(item) },
    add(item) { this.children.push(item) },
    setAttribute(key, value) { this[key] = value },
    removeAttribute(key) { delete this[key] },
    focus() {},
    getBoundingClientRect() { return {top:0} }
  }
}
for (const m of html.matchAll(/<[^>]*\bid="([^"]+)"[^>]*>/g)) {
  assert(!elements.has(m[1]), 'Duplicate id ' + m[1])
  const el = element()
  el.checked = /\bchecked\b/.test(m[0])
  for (const [,key,value] of m[0].matchAll(/\b(min|max|value)="([^"]*)"/g)) el[key]=value
  elements.set(m[1], el)
}
const get = id => {
  assert(elements.has(id), 'Missing id ' + id)
  return elements.get(id)
}
const context = {
  document: {getElementById: get, createElement: element},
  window: {scrollY: 0, innerHeight: 640},
  Option: function(text) { this.text = text }
}
const script = html.match(/<script>([\s\S]+?)<\/script>/)[1]
vm.runInNewContext(script + '\nthis.data = {chapters, art, machineArt, layers, tiers, wirelessBudget, entries, catalogue, index, matches, groups, chapterProducts, quote, usesOf, setRecipe}',context)
const {chapters, art, layers, tiers, wirelessBudget} = context.data
assert.deepEqual(Array.from(chapters, row=>row.key),
  ['oven','heat','storage','power','double','pipes','split','builder','triple','quad','quint','reactor','gear','mars','flight'])
const stage = name => chapters.findIndex(row => row.key === name)
const flight = stage('flight'), split = stage('split'), builder = stage('builder')
assert.deepEqual(Array.from(chapters.filter(row=>!row.optional),row=>row.quest),
  ['01–02','03','04–06','07','08–10','11–13','14–16','17','18','19–21','22–24','25–26','Beyond','27–28'])
assert.equal(get('path').children.length, chapters.length)
assert.equal(get('mobile').children.length, chapters.length)
// The beginner guide builds the complete shell. An optional pipe can replace
// the casing under the reactor later (also covered by reactor.cpp).
assert.equal(layers.join('').split('C').length - 1, 33)
assert.deepEqual([...layers], ['CCCCCCCCC','CCCCWCCRC','CCCCWCCCC','CCCCCCCCC'])
assert.match(chapters[stage('reactor')].steps.join(' '), /33 casings/)
assert.equal(get('pipes').checked, true)
assert.equal(get('wireless').checked, false)
assert.equal(get('ownCore').checked, false)
assert.deepEqual([...chapters[stage('mars')].budget],[31,3,1,9,0,29])
assert.match(chapters[stage('mars')].steps.join(' '),/three Rocket Fuel.*Moon.*Titanium.*Moon Cheese.*Mars.*Ember.*Warden.*Star Core/)
assert.deepEqual([...wirelessBudget], [32,12,7,0,5,0])
assert.deepEqual(Array.from(tiers,t => t[1]), ['Basic','Advanced','Elite','Ultimate'])
assert.equal(get('ultimate').src, art.mek_gas_gray)
const lab = html.match(/<section id="storageLab"[\s\S]*?<\/section>/)[0]
assert.equal(lab.match(/<summary>/g).length,6)
assert.match(lab,/512 different kinds/)
assert.match(lab,/Importer.*Exporter/s)
assert.match(lab,/iron, glass, iron/)
assert.match(lab,/Wireless Grid/)
assert(!/<(?:link|script|img)\b[^>]*(?:src|href)=["']https?:/i.test(html))
const unique = new Set()
for(const [id,key] of Object.entries({gridFace:'pipe_purple',cableFace:'pipe_cyan',control:'pipe_silver',
  driveFace:'pipe_green',diskFace:'disk_1k',importFace:'pipe_blue',exportFace:'pipe_brown',craftFace:'pipe_white',
  remoteFace:'wireless_grid'})) {
  const png = path.join(root, 'PipezMod/assets/zerom_'+key+'.png')
  assert.equal(get(id).src, 'data:image/png;base64,'+fs.readFileSync(png).toString('base64'))
  unique.add(Object.keys(art).find(k=>art[k]===get(id).src))
}
for (const row of chapters) {
  for (const key of [row.icon, ...row.show]) {
    assert.match(art[key], /^data:image\/png;base64,/,key)
    const icon = path.join(root, 'MekanismMod/assets/zerom_' + key + '.png')
    if (fs.existsSync(icon)) assert.equal(art[key].split(',')[1],fs.readFileSync(icon).toString('base64'),key)
    unique.add(key)
  }
}
for (const [key,name,parts] of tiers) {
  const icon = path.join(root, 'MekanismMod/assets/zerom_' + key + '.png')
  assert.equal(art[key], 'data:image/png;base64,'+fs.readFileSync(icon).toString('base64'))
  for (const text of [art[key],name,parts]) assert(get('tiers').innerHTML.includes(text))
  unique.add(key)
}
function cost() {
  return Array.from(get('stats').innerHTML.matchAll(/<strong>(\d+)<\/strong>/g), m => Number(m[1]))
}
function check(key, val) {
  get(key).checked = val
  get(key).onchange()
}
function open(i) {
  get('path').children[i].onclick()
  assert.equal(get('heading').textContent,chapters[i].title)
  assert.equal(get('mobile').selectedIndex,i)
  assert.equal(get('diagram').hidden, i!==stage('reactor'))
  assert.equal(get('starter').hidden, !['storage','power'].includes(chapters[i].key))
  assert.equal(get('storageLab').hidden,i!==stage('storage'))
  assert.equal(get('cropGuide').hidden,i!==stage('split'))
  assert.equal(get('wirelessOption').hidden, i!==flight)
  assert.equal(get('wirelessGuide').hidden, i!==flight || !get('wireless').checked)
  assert.equal(get('wirelessCost').hidden, get('wirelessGuide').hidden)
  assert.equal(get('path').children.filter(el=>el['aria-current']==='step').length,1)
  assert(!get('samples').innerHTML.includes('undefined'))
  assert(!get('tasks').innerHTML.includes('undefined'))
}
// All original milestones still work with the default selections.
open(flight)
assert(!get('options').hidden)
assert.deepEqual(cost(),[38,14,15,8,2])
check('wireless',true)
assert.deepEqual(cost(),[70,26,22,8,7])
assert.equal(get('wirelessGuide').hidden,false)
assert.equal(get('wirelessCost').hidden,false)
assert.match(get('wirelessCost').textContent,/32 iron.*12 osmium.*7 redstone.*5 diamonds/)
assert.match(get('subset').textContent,/12 of the 70/)
assert.match(get('also').textContent,/2 Decay Cores.*1 Star Core.*2 Substrate/)
get('wirelessLimits').open = true
open(stage('gear'))
assert(!get('wirelessLimits').open)
assert.deepEqual(cost(),[84,30,36,24,32])
open(flight)
assert.deepEqual(cost(),[70,26,22,8,7])
check('wireless',false)
assert.deepEqual(cost(),[38,14,15,8,2])
get('one').onclick()
check('pipes',false)
for (let i=0; i<chapters.length; ++i) {
  open(i)
  assert.deepEqual(cost(),Array.from(chapters[i].budget).slice(0,5))
}
assert.match(chapters[split].steps.join(' '),/source water beside a Fluid or Universal Pipe/)
assert.match(chapters[split].steps.join(' '),/Sink.*empty bucket/)
assert.match(chapters[split].tip,/Gas Pipes to a Gas Tank.*Fluid Pipes to a Fluid Tank/)
assert.match(chapters[split].tip,/Chemical Tank.*16,000 mB/)
assert.match(chapters[stage('power')].reserve,/8,000 mB/)
assert.match(chapters[stage('quint')].reserve,/export to storage automatically/)
assert.match(chapters[stage('reactor')].steps.join(' '),/two Fissile Fuel\. The reactor can take fuel from connected storage\./)
assert.match(chapters[flight].reserve,/Land before reading or saving/)
// These core material totals are also enforced against the actual machine
// operations, recipes and Infuser carry-over in progression.inc.
get('total').onclick()
open(stage('oven'))
assert.doesNotMatch(get('also').textContent,/planks/)
assert.match(get('tasks').innerHTML,/craft anywhere/)
open(stage('storage'))
assert.deepEqual(cost(),[14,2,8,5,0])
assert.match(get('also').textContent,/20 cobblestone.*20 planks/)
assert.match(get('save').textContent,/bag first.*within eight blocks/)
assert.match(get('tasks').innerHTML,/Storage Cables.*second chest.*Storage Grid/)
open(stage('power'))
assert.deepEqual(cost(),[16,3,10,5,0])
assert.match(get('also').textContent,/36 cobblestone.*20 planks/)
check('pipes',true)
open(stage('pipes'))
assert.deepEqual(cost(),[29,6,19,11,1])
for (const quarry of [false,true]) for (const pipes of [false,true]) for (const own of [false,true]) for (const wireless of [false,true]) for (const core of [false,true]) {
  check('extra',quarry)
  check('pipes',pipes)
  check('owned',own)
  open(flight)
  check('wireless',wireless)
  assert.equal(get('coreOption').hidden,false)
  check('ownCore',core)
  const total = core ? (quarry ? [296,82,92,121,38] : [286,78,86,111,38])
                     : (quarry ? [327,85,92,130,38] : [317,81,87,120,38])
  if (!pipes) {total[0]-=7; total[2]--; total[3]-=2; total[4]--}
  if (own) total[4]-=29
  if (wireless) {total[0]+=32; total[1]+=12; total[2]+=7; total[4]+=5}
  assert.deepEqual(cost(),total)
  assert.equal(get('wirelessGuide').hidden,!wireless)
  assert.equal(get('wirelessCost').hidden,!wireless)
  assert(get('also').textContent.includes('1 uranium ore for 2 fuel'))
  const supply = get('also').textContent
  const cobble = (quarry ? 60 : 52) + (core ? 0 : 8)
  const wheat = 4 + 2 * quarry + (core ? 0 : 6)
  assert(supply.includes(cobble+' cobblestone · '+(quarry ? 38 : 32)+' planks · 1 gold ingot'))
  assert(supply.includes(' · '+wheat+' wheat'))
  assert.equal(supply.includes('4 Moon Cheese, 8 Titanium and 4 Ember'),!core)
  assert.equal(supply.includes('3 coal for rocket fuel'),!core)
  assert.equal(supply.includes('your Star Core'),core)
  assert(get('also').textContent.includes('3 sticks')!==own)
  assert(get('subset').textContent.includes('Turn '+((quarry ? 142 : 138) + (core ? 0 : 29))+' of'))
  open(stage('heat'))
  assert.deepEqual(cost(),[7,2,1,0,0])
}
open(split)
get('branch').onclick()
assert.equal(get('mobile').selectedIndex,builder)
get('next').onclick()
assert.equal(get('mobile').selectedIndex,stage('triple'))
assert(get('extra').checked)
get('prev').onclick()
assert.equal(get('mobile').selectedIndex,builder)
check('extra',false)
open(split)
get('next').onclick()
assert.equal(get('mobile').selectedIndex,stage('triple'))
get('prev').onclick()
assert.equal(get('mobile').selectedIndex,split)
get('mobile').selectedIndex = flight
get('mobile').onchange()
assert(!get('wirelessGuide').hidden)
get('one').onclick()
assert.deepEqual(cost(),[70,26,22,8,7])
get('next').onclick()
assert.equal(get('mobile').selectedIndex,0)
assert(get('wirelessGuide').hidden && get('wirelessOption').hidden)
assert.deepEqual(cost(),[3,0,0,0,0])
console.log('PASS  offline guide, 15 steps, six storage projects, Moon and Mars, both routes, optional wireless, 32 shopping lists and ' + unique.size + ' embedded item icons')

const {entries, catalogue, index, matches, groups, chapterProducts, quote, usesOf} = context.data
assert.equal(catalogue.length,186)
assert.equal(index.size,186)
assert.equal(entries.length,index.size)
assert.equal(Object.keys(art).length,146)
assert.equal(entries.filter(item=>item.cells).length,120)
assert.equal(entries.filter(item=>item.machine).length,39)
assert(entries.every(item=>!('hand' in item)))
assert.deepEqual([...groups],['Workshop','Parts','Pipes','Storage','Power','Chemistry','Factories',
  'Industry','Meka gear','Food, tools','Beyond','Basics','Processing','Materials'])
for(const row of chapters)assert(index.has(chapterProducts[row.key]),row.key)
assert.equal(matches('redstone','Storage').length,9)
assert.equal(usesOf("Redstone").length,31)
assert.equal(matches('16 k disk')[0].name,'16k Storage Disk')
assert.equal(matches('biofuel')[0].name,'Bio Fuel')
assert.equal(matches('flight')[0].name,'Gravitational Modulating Unit')
assert.equal(matches('wrench')[0].name,'Configurator')
assert.equal(matches('chemical tank')[0],index.get('Gas Tank'))
assert.equal(matches('infinite water')[0],index.get('Sink'))
const sink=index.get('Sink')
assert.equal(sink.group,'Chemistry')
assert.equal(index.get('mB Water').source,sink.name)
assert.equal(sink.row,index.get('Gas Tank').row+1)
assert.equal(sink.station,'Transport / Column 8 / Up 1')
assert.equal(sink.cells,'ABACCC...')
assert.equal(sink.icon,'pipe_gray')
assert.equal(art[sink.icon], 'data:image/png;base64,'+
  fs.readFileSync(path.join(root,'PipezMod/assets/zerom_pipe_gray.png')).toString('base64'))
assert.match(index.get('Gas Tank').note,/Chemical Tank/)
assert.equal(index.get('Universal Pipe').station,'Transport / Column 8 / Up 2')
assert.equal(index.get('Gas Pipe').station,'Transport / Column 8 / Up 3')
assert.equal(index.get('Fluid Pipe').station,'Transport / Column 8 / Down 3')
assert.equal(matches('Iron Redstone','Storage').some(row=>row.name==='Storage Grid'),true)
assert.equal(matches('Cannot be found').length,0)
const partNames=items=>Array.from(items,([name,n])=>[name,n])
const cloche=index.get('Garden Cloche'), wheat=index.get('Wheat')
assert.equal(matches('wheat farm')[0],cloche)
assert.equal(cloche.group,'Chemistry')
assert.equal(cloche.row,sink.row+1)
assert.equal(cloche.station,'Armor / Column 12')
assert.equal(index.get('Big Torch').station,'Decorations / Column 12 / Up 1')
assert.equal(index.get('Blaze Rod').station,'Decorations / Column 12 / Up 5')
assert.equal(index.get('Osmium Ingot').station,'Decorations / Column 12 / Up 3')
assert.equal(index.get('Space Drill').station,'Armor / Column 12 / Down 12')
assert.deepEqual(partNames(quote(index.get('Big Torch'),1,0).parts),[['Torch',4],['Coal Coke',1],['Steel Ingot',2]])
assert.equal(cloche.cells,'AAAABACDC')
assert.equal(art[cloche.icon], 'data:image/png;base64,'+
  fs.readFileSync(path.join(root,'MekanismMod/assets/zerom_workshop_lime.png')).toString('base64'))
assert.deepEqual(partNames(quote(cloche,1,0).parts),[['Glass',5],['Basic Control Circuit',1],['Steel Ingot',2],['Bucket',1]])
assert.equal(wheat.machine,cloche.name)
assert.deepEqual(partNames(quote(wheat,64,2).parts),[['Wheat Seeds',1],['mB Water',6200]])
assert.deepEqual(partNames(quote(wheat,3,3).parts),[['Wheat Seeds',0],['mB Water',0]])
assert.deepEqual(partNames(quote(sink,1,0).parts),[['Glass',2],['Bucket',1],['Iron Ingot',3]])
const short=quote(index.get('Substrate'),4,1)
assert.deepEqual(partNames(short.parts),[['Bio Fuel',6],['mB Hydrogen',300],['mB Water',300]])
assert.equal(quote(index.get('Bio Fuel'),short.parts[0][1],0).total,8)
assert.equal(quote(index.get('Reinforced Alloy'),5,1).parts[1][1],1)
assert.equal(quote(index.get('Reinforced Alloy'),5,0).parts[1][1],2)
let counts=0,links=0
for (const item of entries) {
  assert.equal(matches(item.name)[0],item,item.name)
  if(item.icon)assert.match(art[item.icon], /^data:image\/png;base64,/,item.name)
  if(item.source)assert(index.get(item.source).cells,item.name)
  if(item.machine)assert(index.get(item.machine).cells,item.name)
  if(!item.parts){assert(item.hint);continue}
  assert.equal(matches('',item.group)[item.row-1],item)
  if(item.cells){
    assert.equal(item.cells.length,9)
  }
  item.parts.forEach(([key,n,period],i)=>{
    assert(index.has(key),key)
    assert(usesOf(key).includes(item))
    assert(matches(key,item.group).includes(item),item.name+' <- '+key)
    if(item.cells)assert.equal(Array.from(item.cells).filter(cell=>cell==='ABCDE'[i]).length,n)
    assert(n>0 && period>=0)
    assert.equal(period===0,item===wheat && key==='Wheat Seeds')
    ++links
  })
  for(const want of [1,2,3,4,7,8,9,16,64,9999]){
    for(const have of [0,1,2,want-1,want,want+1]){
      const plan=quote(item,want,have)
      assert(plan.total+have>=want)
      assert(plan.total===0 || plan.total+have-item.amount<want)
      assert.equal(plan.total,plan.batches*item.amount)
      item.parts.forEach(([,n,period],i)=>{
        const qty=plan.parts[i][1]
        assert.equal(qty%n,0)
        if(period)assert(qty*period>=n*plan.batches && (qty-n)*period<n*plan.batches)
        else assert.equal(qty,plan.batches?n:0)
      })
      ++counts
    }
  }
}
console.log('PASS  offline recipe finder, '+entries.length+' items, '+links+' two-way ingredient links, '+counts+' quantity checks, '+Object.keys(art).length+' embedded mod icons')

const {machineArt,setRecipe}=context.data
for(const key of [...'CRDWHOE','off','bolt']){
  const file=key==='bolt'?'bolt.png':'gauge_'+key+'.png'
  const png=fs.readFileSync(path.join(root,'MekanismMod/ui',file))
  assert.equal(machineArt[key],'data:image/png;base64,'+png.toString('base64'))
}
// Follow the buttons emitted by the real renderer. The diagram depicts
// one cycle, while a link should take the full outstanding order with it.
function buttons(id){
  return Array.from(get(id).innerHTML.matchAll(/<button\b([^>]*)>/g),m=>{
    const dataset=Object.fromEntries(Array.from(m[1].matchAll(/data-(\w+)="([^"]+)"/g),a=>[a[1],a[2]]))
    assert(entries[dataset.item],'Unresolved button in '+id)
    return {dataset}
  })
}
function followButton(id,button){
  get(id).onclick({target:{closest:()=>button}})
  assert.equal(get('recipeName').textContent,entries[button.dataset.item].name.replace(/^mB /,''))
}
const machineView=get('machineView')
let passes=0,meters=0,inputs=0,visits=0,goals=0
for(const item of entries){
  const want=item.amount*5+1 || 1, have=1
  setRecipe(item,want,have)
  if(item.cells){
    assert.match(get('recipeHelp').textContent,/Quick Craft.*Cross.*Square to craft.*eight blocks of a Storage Controller.*bag supplies the ingredients first, then storage/i)
    assert(!get('place').innerHTML.includes('Crafting Table'))
  }
  assert.equal(!machineView.hidden,!!item.machine)
  if(!item.machine){
    assert(get('guideGoal').hidden)
    continue
  }
  const {labels,passes:cycles,meters:rows,guideRuns}=item.diagram
  const plan=quote(item,want,have)
  const picture=machineView.innerHTML
  assert(!/undefined|NaN|data-item="-1"/.test(picture),item.name)
  assert.equal(cycles.length,['Steel Ingot','Steel Dust'].includes(item.name)?2:1)
  assert.equal((picture.match(/class="flowArrow"/g)||[]).length,cycles.length)
  assert.equal((picture.match(/class="meterRow /g)||[]).length,rows.length)
  assert.deepEqual(Array.from(picture.matchAll(/<em>([^<]+)<\/em>/g),m=>m[1]),
    Array.from(cycles).flatMap(()=>Array.from(labels).filter(Boolean)),item.name)
  const names=Array.from(picture.matchAll(/<span class="name">([^<]+)<\/span>/g),m=>m[1])
  for(const cycle of cycles){
    cycle.forEach((slot,pos)=>{
      if(!labels[pos])return
      const title=names.shift()
      if(slot)assert.equal(title,slot.item,item.name)
      else assert(['Optional','Empty','Stored'].includes(title))
    })
    ++passes
  }
  assert(!names.length)
  for(const row of rows){
    assert(picture.includes(machineArt[row.change?row.name[0]:'off']))
    const change=(row.change>0?'+':'−')+Math.abs(row.change)
    assert(picture.includes(row.change?change+('CRD'.includes(row.name[0])?' pts':' mB'):'Unused'))
    ++meters
  }
  const controls=buttons('machineView')
  assert.equal(entries[controls[0].dataset.item].name,item.machine)
  const required=buttons('requirements')
  plan.parts.forEach(([name,count],i)=>{
    assert.equal(entries[required[i].dataset.item].name,name)
    assert.equal(+required[i].dataset.amount,count)
    assert.equal(+required[i].dataset.input,i+1)
    assert(controls.some(({dataset})=>+dataset.input===i+1 && entries[dataset.item].name===name),
      'No matching slot or meter for '+item.name+' / '+name)
    ++inputs
  })
  for(const button of controls){
    const {input,item:target}=button.dataset
    const name=entries[target].name
    let expected=1
    if(input && name!=='Water Bucket'){
      assert.equal(name,plan.parts[input-1][0])
      expected=plan.parts[input-1][1]
    }else if(name.startsWith('mB ')){
      expected=rows.find(r=>'mB '+r.name===name).change*plan.batches
    }else if(cycles.length===2 && name===cycles[0][2].item){
      expected=plan.batches
    }
    followButton('machineView',button)
    assert.equal(+get('want').value,expected,item.name+' → '+name)
    get('trail').onclick()
    assert.equal(get('want').value,want)
    assert.equal(get('have').value,have)
    assert.equal(machineView.innerHTML,picture)
    ++visits
  }
  assert.equal(get('guideGoal').hidden,guideRuns===1)
  if(guideRuns>1){
    get('guideGoal').onclick()
    assert.equal(+get('want').value,guideRuns*item.amount)
    assert.equal(get('have').value,have)
    ++goals
  }
}
assert.equal(passes,41)
assert.equal(meters,41)
assert.equal(inputs,64)
assert(goals>0)
// Follow the linked gas supply all the way to the Separator. The bucket
// is one way to fill it. Show both gas outputs for the actual shortfall.
setRecipe(index.get('Substrate'),4,1)
assert.match(get('yield').textContent,/\+300 mB Ethylene/)
const linkTo=name=>buttons('machineView').find(b=>entries[b.dataset.item].name===name)
followButton('machineView',linkTo('mB Hydrogen'))
assert.equal(+get('want').value,300)
assert.equal(get('wantLabel').textContent,'Want (mB)')
assert.match(get('yield').textContent,/150 batches.*300 mB made.*\+150 mB Oxygen/)
assert(machineView.innerHTML.includes('Optional bucket refill'))
assert.equal(+linkTo('Water Bucket').dataset.amount,1)
assert.equal(+linkTo('mB Water').dataset.amount,150)
followButton('machineView',linkTo('mB Water'))
assert.equal(get('recipeName').textContent,'Water')
followButton('place',buttons('place')[0])
assert.equal(get('recipeName').textContent,'Sink')
assert.equal(+get('want').value,1)
get('trail').onclick()
get('trail').onclick()
assert.equal(get('recipeName').textContent,'Hydrogen')
assert.equal(+get('want').value,300)
followButton('machineView',linkTo('mB Oxygen'))
assert.match(get('yield').textContent,/150 batches.*150 mB made.*\+300 mB Hydrogen/)
get('trail').onclick()
get('trail').onclick()
assert.equal(get('recipeName').textContent,'Substrate')
assert.equal(get('want').value,4)
assert.equal(get('have').value,1)
// Wheat remains a vanilla crop. Its optional machine diagram carries a
// single reusable seed and exactly the water needed by the missing wheat.
followButton('machineView',linkTo('Bio Fuel'))
assert.equal(+get('want').value,6)
followButton('machineView',linkTo('Wheat'))
assert.equal(+get('want').value,2)
assert.equal(+linkTo('Wheat Seeds').dataset.amount,1)
assert.equal(+linkTo('mB Water').dataset.amount,200)
followButton('machineView',linkTo('mB Water'))
followButton('place',buttons('place')[0])
assert.equal(get('recipeName').textContent,'Sink')
assert.equal(+get('want').value,1)
for(let i=0;i<4;i++)get('trail').onclick()
assert.equal(get('recipeName').textContent,'Substrate')
assert.equal(get('want').value,4)
assert.equal(get('have').value,1)
open(split)
get('openCloche').onclick()
assert.equal(get('recipeName').textContent,'Garden Cloche')
get('mode').onclick()
get('openWheat').onclick()
assert.equal(get('recipeName').textContent,'Wheat')
assert(!machineView.hidden)
console.log('PASS  Bio Fuel → two wheat → one reusable seed and 200 mB water → Sink, exact return to Substrate')
console.log('PASS  offline diagrams, '+passes+' passes, '+meters+' native gauge rows, '+inputs+' highlighted inputs, '+visits+' link returns and '+goals+' journal quantities')
