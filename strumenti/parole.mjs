// Scrive firmware/parole.h da app/parole.js
import { writeFileSync } from 'node:fs';
import { PAR } from '../app/parole.js';
const l = Object.entries(PAR); for (const [k, w] of l) if (k.length > 15 || w[1].length > 199 || Buffer.byteLength(w[0]) > 39) throw Error('Troppo lunga: ' + k);
writeFileSync(new URL('../firmware/parole.h', import.meta.url), '// File generato da app/parole.js con strumenti/parole.mjs: non modificarlo a mano\nstatic Parola PAR[112] = {\n' + l.map(([k, w]) => `  {"${k}", "${w[1]}", "${w[0]}"},\n`).join('') + `};\nstatic int nPar = ${l.length};\n`);
console.log(l.length + ' parole');
