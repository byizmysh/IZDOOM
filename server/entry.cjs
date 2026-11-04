'use strict';
exports.load=function(name){if(name!=='player')throw Error('Unknown component');return require('./player.cjs');};
exports.createModule=async()=>({async init(){},async start(){},async stop(){},async dispose(){}});
