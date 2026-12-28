// K1: ustawienia Firefoksa w sesji Przeglądarki — /etc/firefox-esr/k1-sesja.js w jej warstwie, obok k1.js. W strefie
// aplikacji ze Sklepu, której linki otwiera Firefox (ADR 0133), na ich miejscu leży k1-linki.js.
// Adresy lokalne też przez przekaźnik: K1 im odmawia (reguła D3), strona nie sięga do programów strefy.
pref("network.proxy.no_proxies_on", "", locked);
pref("network.proxy.allow_hijacking_localhost", true, locked);
// Zamknięcie ostatniej karty nie zamyka przeglądarki: koniec przeglądarki to koniec strefy.
pref("browser.tabs.closeWindowWithLastTab", false);
