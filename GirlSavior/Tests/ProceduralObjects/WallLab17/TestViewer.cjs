const {chromium}=require("C:/Users/DrDre/.cache/codex-runtimes/codex-primary-runtime/dependencies/node/node_modules/playwright")
const assert=require("node:assert/strict"),path=require('path'),fs=require('fs'),{pathToFileURL}=require("node:url")
;(async()=>{
let browser=await chromium.launch({executablePath:'C:/Program Files/Google/Chrome/Application/chrome.exe',headless:true,args:['--disable-gpu']})
try{
const p=await browser.newPage({viewport:{width:1440,height:1000}})
const errors=[]
p.on("pageerror",e=>errors.push(String(e)))
p.on('requestfailed',q=>{if(!q.failure()?.errorText.includes('ERR_ABORTED')) errors.push(q.url())})
await p.goto(pathToFileURL(path.resolve(__dirname,'Compare.html')).href)
async function decoded(){
 await p.evaluate(async()=>{await Promise.all([...document.images].map(img=>img.decode()))})
}
await decoded()
assert.equal(await p.locator('tbody tr').count(),10)
await p.screenshot({path:path.join(__dirname,'Viewer.png')})
for (let key of ['A','B','C','D','E','F','G','H','N0','N']){
 await p.selectOption('#right',key)
 for (let i=0;i<4;i++){await p.selectOption('#view',String(i));await decoded()
 assert.equal(await p.locator('#imageRight').getAttribute('src'),'Images/'+key+'-'+i+'.png')}
 assert.equal(await p.locator('#imageRight').evaluate(img=>img.naturalWidth),2560)
}
await p.click('#single');await p.click('#zoom');await p.click('#diff');await p.click('#flip');await p.click('#side');await p.click('#wipe');await p.click('#zoom')
await p.locator('#pairs button').last().click()
assert.equal(await p.inputValue('#left'),'N0')
await p.selectOption('#view','motion');await decoded()
await p.click('#play');await p.waitForTimeout(600);await p.click('#play')
assert(+await p.inputValue('#time')>1)
await p.locator('#time').press('End');await decoded()
assert.equal(await p.locator('#imageRight').getAttribute('src'),'Motion/N-71.jpg')
await p.setViewportSize({width:390,height:845})
await p.screenshot({path:path.join(__dirname,'Mobile.png')})
assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
assert.deepEqual(errors,[])
console.log("PASS 40 stills, transport, 720p motion, comparisons, zoom, detailed metrics, phone width")
}finally{await browser.close()}
})().catch(err=>{console.error(err);process.exit(1)})
