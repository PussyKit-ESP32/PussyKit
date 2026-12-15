import {build} from 'esbuild';
const app=process.argv.includes('--app'),install=process.argv.includes('--install');
await build({entryPoints:[install?'../../site/assets/install-ui.mjs':app?'../../site/assets/updater-ui.mjs':'vendor-entry.mjs'],bundle:true,format:'esm',platform:'browser',target:'es2022',minify:true,legalComments:'eof',outfile:install?'../../site/assets/install-app.mjs':app?'../../site/assets/updater-app.mjs':'../../site/assets/vendor/esptool-0.7.0.mjs'});
