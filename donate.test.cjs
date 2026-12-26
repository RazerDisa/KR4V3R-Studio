const assert = require('node:assert/strict');
const html = require('node:fs').readFileSync(__dirname+'/donate.html','utf8');
const code = html.split('<script>')[1].split('</script>')[0];
new Function(code);
const overlay = require('node:vm').runInNewContext(code.split('const el=')[0]+';overlay',{URL});
const base='http://localhost:3777/overlay';
assert.equal(overlay(base,''),base);
assert.equal(overlay(base+'?goal=42&view=top','bar'),base+'?goal=42&view=bar');
assert.equal(overlay(base+'?goal=a%26b&key=x','top'),base+'?goal=a%26b&view=top');
for(const bad of ['https://example.com/overlay',base+'/x','http://localhost:3777/','http://x@localhost:3777/overlay'])
  assert.throws(()=>overlay(bad,''));
