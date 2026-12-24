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

## Da sapere
- Il timer vive nell'app: a schermo spento il tempo continua, ma non suona finché non la riapri.
- Le lezioni scritte come «Quando dico luna, balla» funzionano già in Parla. Le altre restano salvate e serviranno al Mac.
- La voce parte dal primo tocco (lo impone l'iPhone) e si sente anche in silenzioso da iOS 17 in poi. Si cambia in Impostazioni, Carattere.
- Ogni parola si può modificare toccandola in Suoni; quelle originali si possono sempre ripristinare.
- Font Oxanium e Saira Semi Condensed, licenza SIL Open Font License 1.1.
