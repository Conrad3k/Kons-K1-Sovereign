// K1: ustawienia Firefoksa, który w strefie aplikacji ze Sklepu otwiera jej linki (ADR 0133) — /usr/share/k1/k1-linki.js
// w warstwie przeglądarki; gosc kładzie je na k1-sesja.js (src/strefa/gosc/linki.c). Reszta ustawień jest z k1.js.
// 127.0.0.1 to sama strefa, bez przekaźnika: po zalogowaniu strona oddaje tam odpowiedź aplikacji.
pref("network.proxy.no_proxies_on", "127.0.0.1", locked);
pref("network.proxy.allow_hijacking_localhost", false, locked);
// Zamknięcie karty wraca do aplikacji.
pref("browser.tabs.closeWindowWithLastTab", true);
// Profil znika razem z oknem: nie ma po co pytać o zapamiętanie hasła.
pref("signon.rememberSignons", false, locked);
