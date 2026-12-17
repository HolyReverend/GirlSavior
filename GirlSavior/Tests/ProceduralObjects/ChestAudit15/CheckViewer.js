const fs=require('fs'),vm=require('vm'),path=require('path'),assert=require('assert');
const code=fs.readFileSync(path.join(__dirname,'Compare.html'),'utf8').split('<script>')[1].split('</script>')[0];
const elements={},nav={children:[],append(a){this.children.push(a)}},bar={};
const document={getElementById(i){return elements[i]??={style:{setProperty(k,v){this[k]=v}}}},querySelector(i){return i=='nav'?nav:bar},createElement(){return {setAttribute(k,v){this[k]=v}}}};
vm.runInNewContext(code,{document});
assert.equal(nav.children.length,10);
let seen=new Set();
for(const button of nav.children){
 button.onclick();assert.equal(button['aria-pressed'],'true');
 for(let i=0;i<(elements.light.hidden?1:2);i++){
 if(i) elements.light.onclick();
 for(const id of ['old','fresh']){
 const file=path.join(__dirname,elements[id].src),fd=fs.openSync(file,'r'),bytes=Buffer.alloc(24);
 fs.readSync(fd,bytes,0,24,0);fs.closeSync(fd);
 assert.equal(bytes.readUInt32BE(16),2560);assert.equal(bytes.readUInt32BE(20),1440);
 seen.add(file);
 }
 assert(elements.old.src.startsWith('BeforeWarmPhoto/')&&elements.fresh.src.startsWith('AfterWarmPhoto/'));
 assert.equal(elements.old.src.split('/').pop(),elements.fresh.src.split('/').pop());
 for(const x of [0,50,100]){bar.value=x;bar.oninput();assert.equal(elements.stage.style['--x'],x+'%')}
 elements.left.onclick();assert.equal(bar.value,100);elements.right.onclick();assert.equal(bar.value,0);elements.both.onclick();assert.equal(bar.value,50);
 }}
assert.equal(seen.size,32);console.log("16 paired views, 2 lights, 3 comparison controls and slider passed");
