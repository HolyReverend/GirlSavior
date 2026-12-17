const fs=require('fs'),vm=require('vm'),path=require('path'),assert=require('assert');
const code=fs.readFileSync(path.join(__dirname,'Compare.html'),'utf8').split('<script>')[1].split('</script>')[0];
const elements={},nav={children:[],append(a){this.children.push(a)}},bar={};
const document={getElementById(i){return elements[i]??={style:{setProperty(k,v){this[k]=v}}}},querySelector(i){return i=='nav'?nav:bar},createElement(){return {setAttribute(k,v){this[k]=v}}}};
vm.runInNewContext(code,{document});
assert.equal(nav.children.length,6);
for(const button of nav.children){
 button.onclick();assert.equal(button['aria-pressed'],'true');
 for(const id of ['old','fresh'])assert(fs.existsSync(path.join(__dirname,elements[id].src)));
 assert(elements.old.src.startsWith('BeforePhoto/')&&elements.fresh.src.startsWith('AfterFinalPhoto/'));
 assert.equal(elements.old.src.split('/').pop(),elements.fresh.src.split('/').pop());
 for(const x of [0,50,100]){bar.value=x;bar.oninput();assert.equal(elements.stage.style['--x'],x+'%')}
}
console.log("6 paired views and slider controls passed");

