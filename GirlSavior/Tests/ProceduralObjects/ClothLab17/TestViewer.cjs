const {chromium}=require("C:/Users/DrDre/.cache/codex-runtimes/codex-primary-runtime/dependencies/node/node_modules/playwright")
const assert=require("node:assert/strict"),path=require('path'),fs=require('fs'),{pathToFileURL}=require("node:url")
;(async()=>{
let browser=await chromium.launch({executablePath:'C:/Program Files/Google/Chrome/Application/chrome.exe',headless:true,args:['--disable-gpu']})
try{
let page=await browser.newPage({viewport:{width:1440,height:960}}),errors=[]
page.on('pageerror',e=>errors.push(String(e)))
await page.goto(pathToFileURL(path.resolve('Compare.html')).href)
await page.waitForSelector('#frame img')
await page.screenshot({path:'Viewer.jpg'})
for(let mode of ['motion','materials']){
 await page.click('#'+mode)
 for(let o=0;o<5;o++){
  await page.selectOption('#object',''+o)
  let ids=await page.locator('#left option').evaluateAll(l=>l.map(x=>x.value))
  for(let id of ids){
   await page.selectOption('#right',id)
   await page.waitForFunction(s=>document.querySelector('#rightLayer img')?.src.includes(s),o+'-'+id+'-0.png')
  }
  await page.selectOption('#view','1')
  await page.waitForFunction(s=>document.querySelector('#rightLayer img')?.src.includes(s),o+'-'+ids.at(-1)+'-1.png')
  await page.selectOption('#view','clip')
  await page.waitForFunction(s=>document.querySelector('#rightLayer img')?.src.includes(s),o+'-'+ids.at(-1)+'-')
  await page.click('#play');await page.waitForTimeout(300);await page.click('#play')
  assert(+await page.inputValue('#time')>0)
  assert.equal(await page.locator('.missing').count(),0)
  await page.selectOption('#view','0')
 }
}
await page.click('#pair');assert.equal(await page.locator('#frame img:visible').count(),2);await page.click('#zoom');await page.click('#flip');await page.click('#wipe')
await page.setViewportSize({width:390,height:844})
await page.screenshot({path:'Mobile.jpg'})
assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
if(process.argv[2])assert.equal(await page.locator('tbody tr').count(),6)
assert.deepEqual(errors,[]);console.log('PASS')
}finally{await browser.close()}
})()
