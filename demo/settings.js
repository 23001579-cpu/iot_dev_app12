const path = require('node:path');
module.exports = {
  uiHost: '127.0.0.1', uiPort: 1882, httpAdminRoot: false, disableEditor: true,
  flowFile: 'flows.json', credentialSecret: false,
  contextStorage: {default: {module:'memory'},disk: {module:'localfilesystem'}},
  nodesDir: path.resolve(__dirname,'../node_modules/@flowfuse/node-red-dashboard')
};
