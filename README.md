# K3-T1

App di K3-T1, il droide da scrivania. Si apre con lo schermo **Plancia**.
Dentro gira lo stesso motore C++ che andrà sulla scheda (`firmware/k3.cpp`, compilato in `public/k3.wasm`).
Finché il droide non è collegato, nell'app vive un K3 virtuale.

## Pubblicarla

### 1. GitHub
1. Su github.com crea un repository nuovo, **privato**, di nome `k3-t1`, vuoto.
2. Apri il repository, "uploading an existing file", e trascina **tutto il contenuto** di questa cartella (non la cartella stessa).
3. "Commit changes".

### 2. Cloudflare
1. Nel pannello Cloudflare vai in Workers, crea un'applicazione e importa il repository `k3-t1` da GitHub.
2. Nome del progetto: `k3-t1` (deve essere uguale a `name` in `wrangler.jsonc`).
3. Comando di build: **vuoto**. Comando di deploy: `npx wrangler deploy` (è quello già proposto).
4. Salva e pubblica. Il database si crea da solo.

Da quel momento ogni modifica su GitHub si pubblica da sola.

### 3. Primo accesso, subito dopo
Apri `https://k3-t1.<tuo-account>.workers.dev` e crea il tuo account. **Il primo che lo crea è il proprietario**, poi non se ne possono creare altri.
Se vuoi stare più tranquillo, prima di aprirla aggiungi nel pannello del Worker, tra le variabili, un segreto `CODICE_INVITO`: l'app lo chiederà alla creazione.

### 4. Sull'iPhone
In Safari: Condividi, "Aggiungi alla schermata Home".

## Password dimenticata
Nel pannello del Worker aggiungi il segreto `NUOVA_PASSWORD` (almeno 10 caratteri), entra con quella, poi cancella il segreto.

## Com'è fatta
| Cartella | Che cosa contiene |
|---|---|
| `src/worker.js` | server: accesso, database, collegamento con K3 e Mac |
| `app/` | l'app: `schermate.html` (pagine), `logica.js`, `stile.css` |
| `app/strumenti.js` | timer, spesa, promemoria, idee, concentrazione, momenti, chiamate, avvisi e valori della Dashboard |
| `app/cruscotto.js`, `app/abitudini.js` | che cosa mostrare e quando: la tabella `PESO` dice quanto conta ogni riquadro nelle quattro parti della giornata |
| `app/capisce.js` | le frasi pratiche che K3 capisce («pasta 9, forno 25», «ricordami…») |
| `app/tempo.js` | date dei promemoria, comune ad app e server |
| `src/cervello.js` | il cervello: capisce la frase con Workers AI, usa gli strumenti, decide faccia, suoni e scheda |
| `src/fonti.js`, `src/parvis-conti.js` | lettura di Parvis e Servizio di campo, uscite, meteo, Wikipedia, calcoli. `parvis-conti.js` è una copia di `worker/shared.js` di Parvis: se cambiano i conti lì, va ricopiata |
| `app/pensiero.js`, `app/scheda.js` | lato app del cervello: domande, voce, app collegate, backup di Cue |
| `app/gioco.js`, `app/svago.js` | dadi e iniziativa di D&D, pagine Dadi e Rime |
| `public/rime/` | parole per le rime: `it.txt` dalla più usata, `en.txt` una riga per ogni suono |
| `src/avvisi.js` | notifiche web push |
| `public/` | quello che Cloudflare pubblica, già pronto |
| `firmware/` | motore di K3, movimenti in `moto.h`, prova di servo e radar in `prova_corpo/`: la Plancia è `sPlancia()`, le forme delle emozioni sono la tabella `PLA` |
| `strumenti/` | `costruisci.mjs` rifà `public/` da `app/` |

Dopo una modifica in `app/`: `npm install`, poi `npm run costruisci`, e carica anche `public/`.
Per provarla sul Mac: `npm run dev`.
Dopo una modifica al motore: `pip install ziglang`, poi `sh firmware/compila.sh` e `npm run costruisci`.

## Il cervello
Ordine: regole imparate («Quando dico X, Y»), comandi pratici di `app/capisce.js`, domande sulle altre app (`diretto`, senza IA), poi il modello di Workers AI. Se un modello non risponde si passa al successivo (`MODELLI`).
Il piano gratuito dà 10.000 Neuroni al giorno: finiti quelli, tutto ciò che non usa l'IA continua a funzionare.

| Richiesta | Che cosa fa |
|---|---|
| `POST /api/cervello` `{"testo":"..."}` | risponde `{testo, emo, frase, fw, dati}`; `fw` sono i comandi già pronti per `k3_cmd`, in ordine |
| `POST /api/ascolta` corpo WAV mono 16 kHz | trascrive e risponde come sopra (`domanda` è la frase capita). Con `?solo` dà solo `{frase}` |

L'app usa la sessione, il droide `Authorization: Bearer <chiave>`.
Le altre app si collegano in Strumenti, Le tue app, con le loro credenziali: K3 conserva solo il numero dell'account. Legge, e aggiunge una voce solo quando glielo dici («ho speso 12 euro per la pizza», «segna due ore di servizio»); «annulla» toglie l'ultima. L'importo viene accettato solo se compare nella frase. Se Parvis, aperta su dati vecchi, copre una spesa appena segnata, K3 ricontrolla dopo 1, 4, 12 e 30 minuti, la rimette una volta sola e avvisa. Se la categoria non è chiara la risposta contiene `scelte`, che l'app mostra come pulsanti.

Da solo parla due volte al giorno al massimo: riassunto del mattino (ora in Strumenti, Avvisi) e un consiglio alle 18:30, solo se serve. Il codice è in `mattino` e `consiglio`, `src/fonti.js`. Cue tiene i dati sul telefono, quindi si importa il suo backup.

Scheda sullo schermo: `{"t":"scheda","tipo":"anello|conto|barre|lista|meteo|numero|mattino|dado","tit":..,"val":..,"sub":..,"a":..,"b":..,"p":0-1,"n":giorni, codice meteo o facce del dado,"tono":"bene|attento|male","v":"nome|valore|0-1;...","ms":..}`

Ascolto: `{"t":"ascolta","on":true}` appena comincia la registrazione zittisce K3 (niente suoni, risposte spontanee o sveglie dei timer, che aspettano la fine); `{"t":"ascolta","on":false}` quando finisce. Senza il secondo si sblocca da solo dopo 40 secondi. Vale anche per il droide vero.

## Senza telecamera (28 dicembre 2026)
K3 non ha più la telecamera né la seconda scheda: niente gesti, visi, foto e diretta. "Guarda" non compare più in Strumenti; il codice (`app/guarda.js`, il ruolo `occhio` in `src/worker.js`, `firmware/testa/`) resta fermo, nel caso tornasse.
Per dare l'idea di guardarti usa il radar: `k3_radar` riceve direzione e distanza e ricava quanto alzare la testa dall'altezza dei tuoi occhi (Impostazioni, Carattere, Sguardo).

## Movimenti
Ogni spostamento della testa è una curva a strappo minimo (`firmware/moto.h`): parte e si ferma piano, e se cambia idea riparte dalla velocità di quel momento. `k3_gira` e `k3_inclina` vanno mandati al servo così come sono, almeno 50 volte al secondo. L'inclinazione va da -20 a +30 gradi.
Gesti nuovi, da usare con `{"t":"testa","mossa":"..."}`: `dubbio`, `riflette`, `abbassa`, `ciondola`, `coccola`, `sospiro`, `assopisce`, `risveglio`. Partono da soli con l'emozione giusta. `{"t":"config","vita":0-10,"occhi":20-90}` regola quanto si muove da solo e l'altezza dei tuoi occhi in centimetri sopra il piano.
`firmware/prova_corpo/` è una prova per i soli servo e radar, da caricare appena arrivano i pezzi.

## Il programma della scheda
`firmware/scheda/` è il programma completo per la Waveshare ESP32-S3-AUDIO-Board (ESP-IDF 5.4): schermo, altoparlante, microfoni, servo, radar, Wi-Fi, collegamento con l'app, cervello online, aggiornamenti. Il carattere resta in `firmware/k3.cpp`, uguale per app e scheda. **Mai provato su una scheda vera.**
- Si compila da solo su GitHub (`.github/workflows/scheda.yml`) quando cambia qualcosa in `firmware/`: prova il motore in un simulatore della scheda e, dal ramo `main`, mette il risultato in `public/firmware/`. Dopo ogni pubblicazione fare `git pull`.
- Prima volta: cavo USB-C dati, Chrome o Edge su computer, pagina `/installa` dell'app. Carica il programma, scrive Wi-Fi e chiave nella scheda, prova i pezzi e regola il centro dei servo.
- Poi: app, Impostazioni, Rete, Aggiorna K3. Ci sono due copie del programma: se quella nuova non si collega entro 5 minuti torna la precedente.
- Senza una rete nota K3 apre la sua (`K3-T1`, password sullo schermo): da lì, su `192.168.4.1`, si sceglie il Wi-Fi. Ricorda le ultime sei reti.
- Ascolto: sempre acceso (si spegne in Impostazioni, Rete). La scheda manda ogni frase sul filo mentre viene detta: `{"t":"voce","chiamato":1}`, pezzi binari PCM mono 16 kHz, `{"t":"voce","fine":1}`. Il server la trascrive e la scarta senza salvarla se non contiene uno dei nomi scelti in Impostazioni, Carattere (`app/nomi.js`; «ehi» non serve); dopo una risposta, per 20 secondi il nome non serve. Riceve i comandi pronti e poi `{"t":"inteso"}`. A comando: pulsante nell'app o tasto centrale della scheda.
- Appena collegata la scheda manda `{"t":"sono","v":"versione"}` e riceve aspetto, parole insegnate e timer, anche con l'app chiusa.
- Presa USB, una riga JSON per volta: `{"t":"stato"}`, `{"t":"installa",...}`, `{"t":"regola","zeroG":..,"zeroI":..,"versoG":..,"versoI":..,"versoR":..,"usGrado":..,"gira180":..}` e tutti i comandi di `k3_cmd`.

## Collegare K3 e il Mac (quando arrivano i pezzi)
WebSocket verso `wss://<indirizzo>/api/filo`, con le intestazioni:
- `Authorization: Bearer <chiave>` (la trovi in Impostazioni, Rete)
- `X-Ruolo: k3` oppure `X-Ruolo: mac`

Passano i messaggi JSON di `firmware/k3.h` e `k3_cmd`, al massimo 4 KB l'uno. Quello che manda l'app arriva a K3 e al Mac, e viceversa. Scrivere `ping` ogni 30 secondi per restare collegati.

| Messaggio | Chi lo manda | Che cosa fa |
|---|---|---|
| `{"t":"avviso","k":"chiama","testo":"È pronto"}` | K3 o Mac | avviso nell'app, notifica, diario. `k`: `chiama`, `campanello`, `mac` |
| `{"t":"stimolo","n":"arriva"}` (o `bentornato`) | Mac o K3 | fa partire i promemoria "quando ti vedo" |
| `{"t":"casa","scena":"via"}` (`arrivo`, `notte`) | app | il Mac lancia la scena in Home Assistant. Per ora nessuno la riceve |
| `{"t":"timer","sec":..,"tot":..,"nome":"PASTA","suono":"allarme allarme","s1":..,"t1":..,"n1":"FORNO","s2":..}` | app | timer principale più altri due, come anelli interni |

## Da sapere
- Timer e promemoria suonano ad app chiusa solo con le notifiche accese (Strumenti, Avvisi), aprendo l'app dalla schermata Home. È una notifica normale: non è una sveglia.
- Le registrazioni delle idee stanno nel database, fino a 3 minuti l'una; senza rete restano sul telefono e salgono dopo.
- Le frasi per il cervello (e la voce) passano da Workers AI, sul tuo account Cloudflare.
- Il meteo viene da Open-Meteo: il telefono gli manda solo le coordinate della città scelta.
- Le abitudini valgono dopo tre giorni diversi alla stessa ora e si dimenticano dopo 60 giorni.
- Le lezioni scritte come «Quando dico luna, balla» funzionano già in Parla. Le altre restano salvate e serviranno al Mac.
- La voce parte dal primo tocco (lo impone l'iPhone) e si sente anche in silenzioso da iOS 17 in poi. Si cambia in Impostazioni, Carattere.
- Ogni parola si può modificare toccandola in Suoni; quelle originali si possono sempre ripristinare.
- Vocabolario: `app/parole.js` è l'unica copia (app, cervello e firmware). Dopo averlo cambiato: `sh firmware/compila.sh`, poi `npm run costruisci`. Una parola è una serie di tratti separati da `|`, ognuno con la lettera della voce e i punti `millisecondi,altezza`: `f` fischio, `n` note, `t` trillo, `v` morbido, `u` urlo, `c` elettrico. Esempio: `f0,62 60,84|t95,84 190,92`.
- Parole nuove: Suoni, Nuova parola. Si fischiano (`app/orecchio.js` trasforma il suono in disegno sul telefono, senza salvarlo né spedirlo), si disegnano o si fanno inventare. Al massimo 50. Il cervello online le conosce per significato e può usarle.
- Traduzione: mentre K3 parla, in basso sullo schermo compare il significato delle parole e quella che sta dicendo è accesa (`config` con `"sott":0` la spegne). Il significato di una parola nuova arriva con `{"t":"parola","id":"..","n":"Torno subito","c":".."}`. Se c'è già una frase scritta, la traduzione non si vede.
- Luci sul petto: i sette LED della scheda audio (WS2812 su GPIO38) seguono quello che fa K3. `k3_luci()` dà 21 numeri, rosso verde blu per ogni luce: 0-3 dietro la colonna nera dall'alto in basso, 4-6 a destra. L'ordine dei LED sulla scheda va scoperto accendendoli uno per volta. `config` con `"led"` da 0 (spente) a 10. La somma è limitata a circa 150 mA e di notte, dalle 23 alle 7, scendono. Nessun programma lampeggia più di tre volte al secondo: lasciarlo così, per chi soffre di epilessia fotosensibile.
- Specchio: con il droide collegato il telefono mostra in diretta il suo schermo. Finché l'app è aperta chiede `{"t":"specchio","on":1}` ogni 5 secondi; K3 risponde dieci volte al secondo con `vivo` (`k3_vivo()`, lo stato in numeri) e con `eco`, la copia dei comandi che scrivono sullo schermo. Sul telefono lo stesso motore ripete tutto con `k3_segui()`. Dopo 12 secondi senza richieste K3 smette. Si spegne in Impostazioni, Rete.
- Cuore: `{"t":"cuore","testo":"Ti voglio bene","ms":7000}` riempie lo schermo con un cuore che batte e la frase sotto.
- Presentazioni (`app/incontri.js`): «mi chiamo Luca», «ciao, sono Anna», «ti presento mio nipote Leo». Bambino o adulto si decide, in ordine, da: persone segnate in Impostazioni, Memoria; età detta; parole usate; altezza della voce (`altezzaVoce`: sopra 270 Hz bambino, sotto 235 adulto, in mezzo frasi adatte a tutti). La voce non viene conservata. Il droide usa la stessa logica mandando un WAV mono a 16 kHz a `/api/ascolta`.
- Tutti i suoni sono calcolati da `k3_audio`: nel progetto non ci sono registrazioni.
- Font Oxanium e Saira Semi Condensed, licenza SIL Open Font License 1.1.
- Rime: frequenze delle parole da wordfreq di Robyn Speer (dati CC BY-SA 4.0), pronuncia inglese dal CMU Pronouncing Dictionary.
- Regole di D&D: System Reference Document 5.2 di Wizards of the Coast (CC BY 4.0), letto da Open5e.
