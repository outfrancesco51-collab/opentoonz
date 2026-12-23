import { CelBrush, CelFill, threshold1bit } from '../js/celbrush.js';
import assert from 'node:assert';
const t = threshold1bit(new Uint8Array([0,100,127,128,200,255]),6,1);
assert.deepEqual([...t],[0,0,0,255,255,255]);
const m=new Uint8Array(200*100), b=new CelBrush({size:6,stabilizer:.4});
b.begin(10,50,1); b.moveTo(m,200,100,100,50,1); b.moveTo(m,200,100,190,50,.2);
assert.ok(m.every(v=>v===0||v===255) && m.filter(Boolean).length>500);
function box(w,h,gap=-1){const a=new Uint8Array(w*h);
 for(let x=10;x<w-10;x++){a[10*w+x]=255;a[(h-11)*w+x]=255;}
 for(let y=10;y<h-10;y++){a[y*w+10]=255;a[y*w+w-11]=255;}
 if(gap>=0)for(let i=0;i<3;i++)a[10*w+gap+i]=0; return a;}
const f=new CelFill();
let r=f.fill(box(120,80),120,80,[[60,40]],{closeGap:0,areaScaling:0},1);
assert.equal(r.filled,98*58);
r=f.fill(box(120,80,60),120,80,[[60,40]],{closeGap:0,areaScaling:0},2);
assert.equal(r.ok,false); assert.equal(r.leaked,true);
r=f.fill(box(120,80,60),120,80,[[60,40]],{closeGap:2,areaScaling:0},3);
assert.ok(r.ok&&r.filled>4000);
const t0=performance.now();
r=f.fill(box(1920,1080),1920,1080,[[960,540]],{closeGap:2,areaScaling:1},4);
console.log(`JS fill 1920x1080: ${r.filled}px in ${(performance.now()-t0).toFixed(1)}ms`);
console.log('ALL PASS');
