'use strict';
// The backend is consumed by IZDOOM during initial setup and final close.
exports.load=function(name){if(name!=='backend')throw Error('Unknown component');return require('./borrowed-player.cjs');};
exports.createModule=async()=>({async init(){},async start(){},async stop(){},async dispose(){}});
