// Copia questo file come segreti.h nella stessa cartella e riempilo. segreti.h non finisce su GitHub.
#pragma once
struct Rete { const char *nome, *password; };
static const Rete RETI[] = {
  {"WiFi di casa", "password"},
  {"iPhone", "password hotspot"}, // sull'iPhone: Hotspot personale, Massimizza compatibilità
};
#define SERVER "k3-t1.TUO-NOME.workers.dev" // l'indirizzo dell'app, senza https://
#define CHIAVE "la chiave che trovi in Impostazioni, Rete"
