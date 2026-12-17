import {PUBLIC_RELEASE} from './public-release-policy.mjs?v=w11-i2-20261217';
export const LOCAL_INSTALLER_ORIGIN='http://127.0.0.1:8792';
export function installerSite(){const l=globalThis.location;return !!l&&((l.origin===PUBLIC_RELEASE.origin&&String(l.pathname).startsWith(PUBLIC_RELEASE.path))||(l.origin===LOCAL_INSTALLER_ORIGIN&&['/','/index.html'].includes(l.pathname)));}
