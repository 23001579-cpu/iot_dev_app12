const path = require('node:path');
module.exports = {
  uiHost: '127.0.0.1',
  uiPort: 1882,
  flowFile: 'flows.json',
  nodesDir: path.resolve(__dirname, '../node_modules/@flowfuse/node-red-dashboard')
};
