// Replay the extension's exact click handler against the built stdio host.
// The chrome object below is a fixture. No browser profile is opened.
import {execFileSync} from "node:child_process";
import {fileURLToPath} from "node:url";
import assert from "node:assert/strict";
const bin = fileURLToPath(new URL("../build/browserhost"+(process.platform==="win32"?".exe":""),import.meta.url));
let click, badge, count=0;
globalThis.chrome = {
  action: {onClicked:{addListener(fn){click=fn}}, setBadgeText({text}){badge=text}},
  runtime: {async sendNativeMessage(name, obj){
    assert.equal(name,"dev.timelens.m0");
    const json = Buffer.from(JSON.stringify(obj));
    const header = Buffer.alloc(4);
    header.writeUInt32LE(json.length);
    const out = execFileSync(bin,[],{input:Buffer.concat([header,json]),timeout:10000,windowsHide:true});
    assert.equal(out.readUInt32LE(),out.length-4);
    count++;
    return JSON.parse(out.subarray(4).toString());
  }}
};
await import("../extensions/chromium/worker.js");
await click();
assert.equal(count,5);
assert.equal(badge,"OK");
console.log("extension fixture -> stdio host: 5/5");
