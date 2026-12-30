// Thử logic trong bộ nhớ. Không gửi lệnh ra mạng hoặc tới động cơ.
const test = require('node:test');
const assert = require('node:assert/strict');
const nodes = require('../node-red/flows.json');
const code = new Function('msg', 'context', nodes.find(n => n.id === 'model').func);
const prefix = 'pillbox/pb01/';
const slots = [1,2].map(person=>({person,enabled:true,name:'Người '+person,drug:'Mẫu',time:'07:30',min_g:5}));
function init(){
  const context = new Map();
  const run = (topic,payload)=>code({topic,payload},context);
  const from = (topic,payload)=>run(prefix+topic,payload);
  const act = (action,attrs={})=>run('ui',{action,person:1,...attrs})[0];
  const view = ()=>run('tick',{})[1].payload;
  from('status',{online:true,ts:Math.floor(Date.now()/1000)});
  from('state',{mode:'IDLE'});
  from('sensor/weight',{stable:true,ready:true,empty:true,calibrated:true,zeroed:true,g:0});
  from('schedule/active',{slots,revision:1});
  from('tray/1',{left:7,next:1,locked:false});
  from('tray/2',{left:6,next:2,locked:false});
  return {view,act,from};
}
test('6 trang và 7 kênh nhận MQTT/TLS',()=>{
  assert.equal(nodes.filter(n=>n.type==='ui-page').length,6);
  assert.equal(nodes.filter(n=>n.type==='mqtt in').length,7);
  assert.equal(nodes.find(n=>n.type==='tls-config').verifyservercert,true);
});
test('Bảy lệnh, chờ ESP32 xác nhận từng lệnh, từ chối lần thứ tám',()=>{
  const {act,from,view}=init();
  for(let remaining=7;remaining>0;remaining--){
    const tx=act('dispense');
    assert.equal(tx.topic,prefix+'cmd/dispense');
    assert.equal(tx.retain,false);
    assert.equal(view().trays[0].left,remaining);
    assert.equal(act('dispense'),null);
    const stamp=JSON.parse(tx.payload).stamp;
    from('tray/1',{left:remaining-1,next:Math.min(7,9-remaining),locked:false});
    from('event',{person:1,type:'OK',stamp});
  }
  assert.equal(act('dispense'),null);
  assert.deepEqual(view().trays.map(t=>t.left),[0,6]);
  assert.equal(view().trays[0].next,7);
});
test('Sửa ngưỡng riêng từng người, chỉ cập nhật theo phản hồi',()=>{
  const {act,from,view}=init();
  const tx=act('save',{slots:[{...slots[0],min_g:12},slots[1]]});
  assert.equal(tx.topic,prefix+'schedule/set');
  assert.equal(view().slots[0].min_g,5);
  const p=JSON.parse(tx.payload);
  from('schedule/active',{slots:p.slots,revision:p.stamp});
  assert.deepEqual(view().slots.map(s=>s.min_g),[12,5]);
  assert.equal(view().pending,null);
});
for(const [name,topic,data] of [
  ['Mất kết nối','status',{online:false}],
  ['Bản tin cũ','status',{online:true,ts:1600000000}],
  ['Trạng thái bận','state',{mode:'MOVE'}],
  ['Khóa khay','tray/1',{left:2,next:6,locked:true}],
  ['Mất tín hiệu cân','sensor/weight',{ready:false}],
  ['Trên đĩa có vật','sensor/weight',{ready:true,stable:true,zeroed:true,calibrated:true,empty:false,g:3}]
]){
  test(name,()=>{
    const {act,from}=init();
    if(name==='Bản tin cũ')from('status',{online:false});
    from(topic,data);
    if(topic==='sensor/weight')assert.ok(act('dispense'));
    else assert.equal(act('dispense'),null);
  });
}
test('Không tự tăng bộ đếm khi yêu cầu nạp lại',()=>{
  const {act,view}=init();
  assert.equal(act('tray_reset',{person:2}),null);
  assert.ok(act('tray_reset',{person:2,confirm:true}));
  assert.equal(view().trays[1].left,6);
});
test('Lịch sử loại sự kiện lặp, giữ 7 lượt mỗi khay',()=>{
  const {from,view}=init();
  for(let i=0;i<10;i++)from('event',{type:'TAKEN',person:1,ts:1710000000+i});
  from('event',{type:'TAKEN',person:1,ts:1710000009});
  assert.deepEqual(view().history.map(x=>x.length),[7,0]);
  assert.equal(view().history[0][1].ts,1710000008);
});

for (const mode of ['IDLE','CHECK','PICK']) test('Nhả tiếp khi không có cân ở '+mode,()=>{
  const {act,from,view}=init();
  from('sensor/weight',{ready:false});
  from('state',{mode});
  const stamp=JSON.parse(act('dispense').payload).stamp;
  from('event',{type:'UNVERIFIED',person:1,ts:1710000000,stamp});
  assert.equal(view().history[0][0].type,'UNVERIFIED');
  assert.ok(act('dispense',{person:2}));
});
test('Nạp khay khi chưa có cân',()=>{
  const {act,from}=init();
  from('sensor/weight',{ready:false});
  assert.ok(act('tray_reset',{confirm:true}));
});
