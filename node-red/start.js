'use strict';
const fs=require('node:fs'), path=require('node:path'), tls=require('node:tls');
const {fork}=require('node:child_process');
const {dir,file,setup}=require('./setup');
const config=fs.existsSync(file)?JSON.parse(fs.readFileSync(file)):setup('127.0.0.1');
const read=name=>fs.readFileSync(path.join(dir,name));
const broker=require('aedes')({id:'pb01'});
const root='pillbox/pb01/';
const inbound=['status','state','tray/1','tray/2','sensor/weight','schedule/active','event'].map(s=>root+s);
const outbound=['schedule/set','cmd/dispense','cmd/silence','cmd/tray_reset','cmd/jog','cmd/tare','cmd/calibrate'].map(s=>root+s);
broker.authenticate=(c,user,pass,done)=>{
  const ok=['device','dashboard'].includes(user) && c.id==='pb01-'+user && pass?.toString()===config[user];
  if(ok)c.role=user;
  done(null,!!ok);
};
broker.authorizePublish=(c,p,done)=>{
  const allowed=c.role==='device'?inbound:outbound;
  const valid=allowed.includes(p.topic) && p.payload.length<=2048 && (!p.retain || p.topic===root+'status');
  done(valid?null:Error('Topic hoặc retain không hợp lệ'));
};
broker.authorizeSubscribe=(c,s,done)=>{
  const allowed=c.role==='dashboard'?inbound:[root+'cmd/+',root+'schedule/set'];
  done(null,allowed.includes(s.topic)?s:null);
};
broker.on('clientReady',c=>console.log('[MQTT] Connected:',c.id));
broker.on('clientDisconnect',c=>console.log('[MQTT] Disconnected:',c.id));
const ssl={cert:read('server.pem'),key:read('server.key'),minVersion:'TLSv1.2'};
const servers=[];
let child;
function stop(code=0){
  if(child && child.exitCode===null)child.kill();
  for(const s of servers)s.close();
  broker.close(()=>process.exit(code));
  setTimeout(()=>process.exit(code),1800).unref();
}
process.once('SIGINT',()=>stop());process.once('SIGTERM',()=>stop());
async function main(){
  for(const ip of new Set(['127.0.0.1',config.ip])){
    const server=tls.createServer(ssl,broker.handle);
    servers.push(server);
    await new Promise((ok,bad)=>server.once('error',bad).listen(8883,ip,ok));
  }
  const flow=JSON.parse(fs.readFileSync(path.join(__dirname,'flows.json')));
  flow.find(n=>n.id==='pb_tls').ca=path.join(dir,'ca.pem');
  fs.writeFileSync(path.join(dir,'flows.json'),JSON.stringify(flow));
  fs.writeFileSync(path.join(dir,'flows_cred.json'),JSON.stringify({pb_broker:{user:'dashboard',password:config.dashboard}}),{mode:0o600});
  console.log('MQTT/TLS '+config.ip+':8883');
  if(config.ip==='127.0.0.1')console.log('Chỉ chạy cục bộ. Để kết nối ESP32, chạy npm run setup -- <IPv4 LAN>.');
  child=fork(require.resolve('node-red/red.js'),['-u',dir,'-s',path.join(__dirname,'settings.js')]);
  child.once('exit',code=>stop(code||0));
}
main().catch(err=>{console.error(err.message);stop(1)});
