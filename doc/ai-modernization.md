# Modernizace AI integrace v Arduino Editoru

HTTP klient už umí základní požadavky Responses a Chat Completions.
Interaktivní chat dnes interpretuje vlastní bloky INFO_REQUEST a PATCH.
CLI chat posílá celý transcript a ve výchozím nastavení spouští codex exec.

## 1. HTTP adaptéry a profily

Oddělit formát HTTP API od adresy endpointu. U nových OpenAI profilů nabídnout
Responses. Zachovat stávající URL, autentizaci, vlastní parametry a původní režim
starých profilů. Sdílet serializaci a dekódování mezi synchronními a asynchronními
voláními. Vedle textu dekódovat typovaná volání, usage a stav dokončení.

## 2. Operace editoru a nativní function calling

Vyčlenit operace pro kontext editoru, FQBN, soubory sketche, čtení rozsahu včetně
neuložených bufferů, hledání, symboly a diagnostiku. Pro HTTP přidat návrh změny
přes pracovní kopii a existující diff. Při změně výchozího bufferu návrh označit
jako zastaralý. Každý nástroj validuje vstup a vrací strukturovaný výsledek.

Zapínat po profilech. Pro Responses používat store: false a přenášet typované
položky a výsledky s call_id. Pro Chat Completions přenášet assistant tool_calls
a tool zprávy s tool_call_id. Obsloužit více volání, limit kol, timeout a zrušení.
Po ověření obou variant přidat SSE a čekat na kompletní argumenty před spuštěním.

## 3. Lokální MCP

Zpřístupnit čtecí operace přes Streamable HTTP na 127.0.0.1 s náhodným portem
a tokenem pro otevřený sketch. Podporovat initialize, tools/list a tools/call.
Kontrolovat token, Host, Origin a skutečný kořen cest po vyhodnocení symlinků.
K wxWidgets bufferům přistupovat na UI vlákně. Zavřením sketche zneplatnit přístup.
Nabídnout konfiguraci pro externí klienty.

## 4. Codex app-server

Přidat nový profil s dlouho běžícím procesem se stdio a existujícím přihlášením.
Použít initialize, initialized, thread/start, turn/start a turn/interrupt.
Pro každý tah zobrazovat průběh, výsledek a žádosti o schválení. Podprocesu předat
lokální MCP bez změn globální konfigurace. Zápisy povolit v sandboxu sketche,
síť pro příkazy vypnout ve výchozím stavu. Používat dočasné vlákno při vypnuté
historii, jinak uložit threadId pro thread/resume. Přerušený tah automaticky
neopakovat. První ověření provést s Codex CLI 0.175.0.

## 5. Přímé zápisy a přechod

Před zápisovým tahem nabídnout u neuloženého sketche uložení nebo zrušení.
Porovnat disk před tahem a po dokončení, přerušení i pádu. Obnovit čisté buffery
a zachovat souběžné uživatelské změny s možností porovnání. Aktualizovat strom,
diagnostiku a přehled změn v chatu. App-server nabídnout jako výchozí pro nové
profily až po ověření. Staré CLI profily a JSONL historie ponechat čitelné.
Textovou orchestraci odstranit až po migraci zbývajících volajících.

## Ověření

- HTTP fixtures pro oba formáty, více volání, chybné argumenty, neznámý nástroj,
  přerušený stream, limit kol a zrušení. Ověřit oba formáty se skutečným endpointem.
- MCP klient přečte neuložený buffer. Neplatný token, únik cesty a zavřený sketch
  skončí chybou.
- Codex udrží dva tahy v jednom vlákně, zavolá MCP, obnoví uloženou konverzaci
  a obslouží zrušení, odmítnutí eskalace a pád. Ověřit vytvoření, změnu a smazání
  souboru i konflikt s editací. Prověřit macOS, Linux a Windows.
- Vyzkoušet načtení starých profilů a historie, vysvětlení výběru, dokumentaci
  a opravu diagnostiky.

## Specifikace

- [OpenAI Responses](https://developers.openai.com/api/docs/guides/migrate-to-responses)
- [OpenAI function calling](https://developers.openai.com/api/docs/guides/function-calling)
- [MCP transporty](https://modelcontextprotocol.io/specification/2025-11-25/basic/transports)
- [Codex App Server](https://learn.chatgpt.com/docs/app-server)

## Zapnutí nové integrace

- V HTTP profilu vyberte **Responses** nebo **Chat Completions** a zaškrtněte
  **Use native tools in HTTP chat**. Výchozí režim přenáší JSON. Pro příjem SSE
  nastavte v parametrech požadavku `{"stream": true}`. Editor nejprve sestaví
  úplnou odpověď, potom provede její volání nástrojů.
- HTTP nástroje čtou seznam souborů, rozsahy řádků, kontext editoru, symboly,
  výsledky hledání a diagnostiku. Pro úpravu existujícího souboru model zadává
  přesný unikátní původní text a náhradu. Editor nabídne diff a po schválení
  změní buffer. Nové soubory může vytvářet Codex v režimu přímých zápisů.
- Pro chat přes Codex vytvořte profil **Codex app-server**, nastavte cestu
  k přihlášenému Codex CLI a případně model. Codex má vlastní vlákno a editor mu
  předá přístup k lokálním čtecím nástrojům. Rozpracovaný tah lze zastavit
  klávesou Esc v chatu. Původní CLI profily lze dál vybírat samostatně.
- Tlačítko **MCP** v chatu zobrazí aktuální URL a autorizační hlavičku pro externí
  MCP klient. Konfigurace platí pro otevřený sketch. MCP zpřístupňuje čtecí
  operace, návrhy HTTP úprav se schvalují přímo v editoru.

## Ověřeno při implementaci

- Build editoru na macOS arm64.
- Sestavení fragmentovaných Chat Completions volání, načtení ukončovací události
  Responses a odmítnutí nedokončeného SSE streamu.
- Dva tahy Codex CLI 0.175.0 v jednom dočasném vlákně s lokálním simulovaným
  Responses endpointem, bez požadavků na placený model.
- MCP HTTP listener s platným tokenem, chybným tokenem a odmítnutím Originu.

Živé modelové endpointy, celý tok v grafickém editoru a buildy pro Linux a Windows
zbývá ověřit před změnou výchozích režimů. Původní orchestraci stále potřebují
staré profily a stávající specializované akce nad kódem.
