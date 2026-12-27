Due cavi stereo a 48 kHz, 32 bit («Cavo 1» e «Cavo 2»).

Novità della 0.1.1:
- Corretto il nome delle uscite: si chiamavano tutte e due «Speakers».
- **Installa.cmd**: controlla Secure Boot, modalità test e file; se manca qualcosa si ferma senza cambiare niente. Crea un punto di ripristino e, se il driver non parte, rimette tutto come prima.
- **Togli.cmd**: toglie cavi, driver e certificato.
- **LEGGIMI.txt**: istruzioni passo passo, compreso cosa fare se Windows non riparte.

Durante la compilazione il driver viene installato su un Windows Server 2025 vero, ci si suona e registra dentro per un minuto a cavo, si apre e chiude 240 volte e si toglie.

**Non è ancora stato provato su un PC di casa, né su Windows 10.** Ha una firma di prova: serve Windows in modalità test. Provalo su un PC non importante.
