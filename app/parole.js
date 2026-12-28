// Il vocabolario di K3. È l'unica copia: la usano l'app, il cervello online e il firmware (strumenti/parole.mjs scrive firmware/parole.h).
// id: [che cosa significa, disegno, frase che gliela fa dire].
// Disegno: tratti separati da |, punti "millisecondi,altezza" con altezza da 0 a 100. La lettera davanti al tratto dice con che voce lo fa:
// f fischio, n note a scatti, t trillo, v basso da sintetizzatore, u urlo, c elettrico. Senza lettera è un fischio.
export const PAR = {
  ciao: ['Ciao', 'f0,48 70,84 150,60|n180,70 420,88|f450,74 560,96'], si: ['Sì', 'f0,62 60,84|f95,84 190,92'], no: ['No', 'v0,56 130,40|v170,44 380,24'],
  boh: ['Non ho capito', 'f0,44 110,74 200,50|n240,52 420,66|f460,56 640,92'], domanda: ['Domanda', 'f0,52 120,56|f150,58 330,94'], capito: ['Ho capito', 'f0,56 70,56|f100,74 220,80'],
  felice: ['Sono felice', 'f0,62 60,90 120,66|f150,70 210,96 270,72|t300,78 620,92'], bene: ['Ti voglio bene', 'v0,44 240,62 420,50|f460,66 640,88 900,70|t920,70 1150,78'],
  grazie: ['Grazie', 'f0,60 80,78|v110,60 260,70|f290,72 380,94 520,84', 'grazie, grazie mille'], scusa: ['Scusa', 'f0,70 160,48|v200,46 380,38|f420,46 600,64', 'chiedi scusa'],
  bravo: ['Bravo', 'f0,66 90,88|t120,80 380,90|f410,84 500,98', 'ce l’ho fatta, ho finito'], evviva: ['Evviva', 'f0,50 160,94|n190,70 440,94|t460,84 760,96', 'evviva, festeggiamo'], risata: ['Ahah', 'f0,70 40,88 80,70|f100,72 140,90 180,72|f200,74 240,92 280,74|t300,78 560,64', 'ridi, fai una risata'],
  giorno: ['Buongiorno', 'v0,40 200,56|n230,62 480,84|f510,70 640,96 760,86', 'buongiorno, buon giorno'], notte: ['Buonanotte', 'f0,72 200,60|f230,62 460,46|v500,44 900,20'], addio: ['A dopo', 'f0,84 120,66|f150,74 260,58|n290,60 460,50|f490,56 640,78', 'a dopo, a più tardi, ci vediamo'],
  wow: ['Che sorpresa', 'f0,34 190,98 260,92|t300,90 620,82'], penso: ['Sto pensando', 'n0,50 380,56|f430,60 520,52|n570,54 820,62'], perche: ['Perché?', 'f0,58 90,50|n120,54 280,62|f300,58 520,98'], forse: ['Forse', 'f0,60 140,70 280,56|f320,62 460,54'],
  fatto: ['Fatto', 'f0,58 50,58|f80,70 130,70|f160,82 340,90'], ecco: ['Ecco', 'n0,60 140,70|f170,72 230,96 340,92'], vado: ['Vado', 'n0,50 260,64|f290,62 400,82|f420,74 520,90'], andiamo: ['Andiamo', 'n0,54 200,66|f220,60 320,84|f330,64 430,88|f440,70 580,98', 'andiamo, si parte'],
  vieni: ['Vieni qui', 'f0,56 110,80|f140,56 250,84|n280,70 420,80', 'chiamami'], aspetta: ['Aspetta', 'f0,76 50,76|f120,76 170,76|f260,62 460,58', 'aspetta, un attimo'], basta: ['Basta', 'c0,50 90,50|c130,50 220,50|u250,56 420,34', 'basta'],
  triste: ['Sono triste', 'f0,74 220,62|v260,58 640,34|f700,44 1050,22'], rabbia: ['Sono arrabbiato', 'u0,40 140,66|u180,38 330,70|v360,40 560,20'], paura: ['Ho paura', 'u0,88 90,72|t120,90 420,78|f450,88 620,50'], aiuto: ['Aiuto', 'u0,70 180,98|f200,96 300,70|u330,70 520,98|f540,94 700,60', 'aiuto, urla'],
  sonno: ['Ho sonno', 'v0,50 420,58 760,34|f820,40 1300,14'], uffa: ['Uffa', 'v0,46 130,52 480,18'], fusa: ['Fusa', 'v0,22 160,34 320,22|v350,24 520,38 700,20'], psst: ['Psst', 'f0,96 35,96|u70,92 130,98|f160,96 200,96'], ehi: ['Ehi', 'f0,50 60,92|f95,90 150,62'],
  giro: ['Mi gira la testa', 'f0,72 130,42 260,70|f270,68 400,36 530,62|v560,58 820,22'], guarda: ['Guarda lo schermo', 'f0,70 60,70|f95,82 155,82|f190,66 360,96 420,88'], musica: ['Musica', 'n0,50 340,74|f380,74 500,74|f520,84 720,84', 'canta, canta qualcosa'], nome: ['Sono K3-T1', 'c0,62 90,62|f120,80 190,80|c220,80 290,80|f320,80 390,80|n440,60 600,72|f620,66 760,94', 'come ti chiami, chi sei, presentati'],
  pericolo: ['Pericolo', 'u0,94 110,66|f130,92 190,70|u220,94 330,66|f350,92 420,70'], errore: ['Errore', 'u0,60 120,44|c170,40 330,34|v360,36 560,16'], allarme: ['Tempo scaduto', 'c0,88 110,88|f140,72 240,72|c280,88 390,88|f420,72 520,72|t550,84 800,92'],
  acceso: ['Acceso', 'c0,30 120,30|f150,34 380,86|n420,72 640,88|f670,90 780,90'], spento: ['Spento', 'f0,86 90,80|n120,72 320,50|f350,56 760,12'], ora: ['Ore', 'c0,70 60,70|f100,60 180,60'], minuti: ['Minuti', 'f0,64 40,64|f70,64 110,64'], gradi: ['Gradi', 'f0,52 90,72 180,52'],
};
// le voci tra cui scegliere quando gli insegni un suono
export const VOCI = { f: ['Fischio', 'liscio e pulito'], n: ['Note', 'salta da una nota all’altra'], t: ['Trillo', 'vibra veloce'], v: ['Basso', 'profondo e morbido, da sintetizzatore'], u: ['Urlo', 'ruvido e forte'], c: ['Elettrico', 'un bip metallico'] };
