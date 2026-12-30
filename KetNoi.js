'use strict';
const fs=require('node:fs'), os=require('node:os'), path=require('node:path');
const {execFileSync}=require('node:child_process');
const {createInterface}=require('node:readline/promises');
async function check(){
  process.chdir(__dirname);
  const ips=Object.values(os.networkInterfaces()).flat().filter(n=>n.family==='IPv4'&&!n.internal&&/^(10\.|192\.168\.|172\.(1[6-9]|2\d|3[01])\.)/.test(n.address)).map(n=>n.address);
  const config=fs.existsSync('.runtime/private.json')?JSON.parse(fs.readFileSync('.runtime/private.json')):null;
  const dir='firmware/PB01/';
  let ip=config?.ip;
  if(!ips.includes(ip)){
    if(!ips.length) throw Error('Không thấy IP LAN. Kiểm tra mạng Wi-Fi hoặc Ethernet.');
    console.log('IP máy tính đang có:',ips.join(', '));
    if(config) console.log('IP cũ:',ip,'. Đổi IP sẽ tạo chứng chỉ mới và cần nạp lại ESP32.');
    const rl=createInterface({input:process.stdin,output:process.stdout});
    try{ip=(await rl.question('Nhập IP máy tính cùng mạng ESP32, hoặc Enter để chỉ xem Dashboard: ')).trim();}
    finally{rl.close();}
    if(!ip && (!config||config.ip==='127.0.0.1'))return;
    if(!ips.includes(ip))throw Error('Chưa chọn IP khả dụng. Giữ nguyên cấu hình cũ.');
  }
  const header=dir+'Network.h';
  const before=fs.existsSync(header)?fs.readFileSync(header,'utf8'):'';
  execFileSync(process.execPath,[path.join('node-red','setup.js'),ip],{stdio:'inherit'});
  if(before!==fs.readFileSync(header,'utf8')) console.log('Network.h đã thay đổi. Cần biên dịch và nạp lại ESP32.');
  const wifi=dir+'WifiPrivate.h';
  if(!fs.existsSync(wifi))fs.copyFileSync(dir+'WifiPrivate.example.h',wifi);
  if(!/#define\s+WIFI_SSID\s+"[^"]+"/.test(fs.readFileSync(wifi,'utf8'))) {
    console.log('Điền Wi-Fi 2.4 GHz vào '+wifi+' trên máy này, lưu rồi nạp ESP32.');
    if(process.platform==='win32')require('node:child_process').spawn('notepad.exe',[wifi],{stdio:'ignore'}).unref();
  }
  console.log('Aedes LAN '+ip+':8883 | Dashboard http://127.0.0.1:1882/dashboard/page5');
}
check().catch(e=>{console.error(e.message);process.exitCode=1;});
