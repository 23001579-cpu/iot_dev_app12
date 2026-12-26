'use strict';
const fs = require('node:fs'), path = require('node:path'), crypto = require('node:crypto');
const pki = require('node-forge').pki;
const dir = path.resolve(__dirname,'..','.runtime');
const file = path.join(dir,'private.json');
const save = (name,data) => fs.writeFileSync(path.join(dir,name),data,{mode:0o600});
function setup(ip) {
  if (!require('node:net').isIPv4(ip) || !(ip==='127.0.0.1' || /^(192\.168\.|10\.|172\.(1[6-9]|2\d|3[01])\.)/.test(ip)))
    throw Error('Nhập IPv4 mạng nội bộ của máy chạy Node-RED.');
  fs.mkdirSync(dir,{recursive:true,mode:0o700});
  const prior=fs.existsSync(file) ? JSON.parse(fs.readFileSync(file)) : null;
  if(prior && prior.ip===ip && fs.existsSync(path.join(dir,'ca.pem')) && fs.existsSync(path.join(dir,'server.key')) && fs.existsSync(path.join(dir,'server.pem'))) return prior;
  function cert(name,issuer,signer) {
    const key=pki.rsa.generateKeyPair(2048);
    const c=pki.createCertificate();
    c.publicKey=key.publicKey;
    c.serialNumber='01'+crypto.randomBytes(15).toString('hex');
    c.validity.notBefore=new Date(Date.now()-86400000);
    c.validity.notAfter=new Date(Date.now()+3*365*86400000);
    c.setSubject([{name:'commonName',value:name}]); c.setIssuer((issuer||c).subject.attributes);
    c.setExtensions(issuer ? [
      {name:'basicConstraints',cA:false},
      {name:'keyUsage',digitalSignature:true,keyEncipherment:true},
      {name:'extKeyUsage',serverAuth:true},
      {name:'subjectAltName',altNames:[{type:2,value:'pb01.local'},{type:2,value:ip},...Array.from(new Set([ip,'127.0.0.1'])).map(ip=>({type:7,ip}))]}
    ] : [{name:'basicConstraints',cA:true},{name:'keyUsage',keyCertSign:true,cRLSign:true}]);
    c.sign(signer||key.privateKey,require('node-forge').md.sha256.create());
    return [c,key.privateKey];
  }
  const [ca,k]=cert('PB01 local CA'),[server,priv]=cert('pb01.local',ca,k);
  save('ca.pem',pki.certificateToPem(ca)); save('server.pem',pki.certificateToPem(server));
  save('server.key',pki.privateKeyToPem(priv));
  const secret=()=>crypto.randomBytes(24).toString('hex');
  const conf={ip,device:secret(),dashboard:secret()};
  save('private.json',JSON.stringify(conf));
  return conf;
}
if(require.main===module){
  const c=setup(process.argv[2]);
  const pem=fs.readFileSync(path.join(dir,'ca.pem'),'utf8').replace(/\r/g,'');
  const file=path.join(__dirname,'..','firmware','PB01','Network.h');
  fs.writeFileSync(file,'#pragma once\n#define MQTT_HOST "'+c.ip+'"\n#define MQTT_PASS "'+c.device+'"\nstatic const char MQTT_CA[] = R"PEM('+pem+')PEM";\n',{mode:0o600});
  console.log('Đã tạo Network.h cho '+c.ip+'. Giữ kín tệp này và thư mục .runtime.');
}
module.exports={setup,dir,file};
