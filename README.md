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
| `src/avvisi.js` | notifiche web push |
| `public/` | quello che Cloudflare pubblica, già pronto |
| `firmware/` | motore di K3: la Plancia è `sPlancia()`, le forme delle emozioni sono la tabella `PLA` |
| `strumenti/` | `costruisci.mjs` rifà `public/` da `app/` |

Dopo una modifica in `app/`: `npm install`, poi `npm run costruisci`, e carica anche `public/`.
Per provarla sul Mac: `npm run dev`.
Dopo una modifica al motore: `pip install ziglang`, poi `sh firmware/compila.sh` e `npm run costruisci`.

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
- Il meteo viene da Open-Meteo: il telefono gli manda solo le coordinate della città scelta.
- Le abitudini valgono dopo tre giorni diversi alla stessa ora e si dimenticano dopo 60 giorni.
- Le lezioni scritte come «Quando dico luna, balla» funzionano già in Parla. Le altre restano salvate e serviranno al Mac.
- La voce parte dal primo tocco (lo impone l'iPhone) e si sente anche in silenzioso da iOS 17 in poi. Si cambia in Impostazioni, Carattere.
- Ogni parola si può modificare toccandola in Suoni; quelle originali si possono sempre ripristinare.
- Font Oxanium e Saira Semi Condensed, licenza SIL Open Font License 1.1.
