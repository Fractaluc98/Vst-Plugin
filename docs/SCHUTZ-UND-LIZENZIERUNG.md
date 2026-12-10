# FractalKeys – Schutz des geistigen Eigentums, Software-Sicherheit und kommerzielle Lizenzierung

Stand 9.12.2026. **Nur Analyse und Konzept.** Keine Codeänderung, kein externes Lizenzsystem, keine Änderung an `main` oder offiziellen Releases.
Hinweis: Das ist eine technische und organisatorische Einschätzung, **keine Rechtsberatung**. Die rechtlichen Punkte (Urheberrecht, EULA, Verbraucherrecht, DSGVO, Marke) sollte vor dem ersten Verkauf eine Anwältin oder ein Anwalt für IT-/Urheberrecht in Österreich prüfen.

---

## 0. Ist-Zustand (geprüft am Repository)

| Punkt | Befund | Bewertung |
|---|---|---|
| Sichtbarkeit des Repos | `Fractaluc98/Vst-Plugin` ist **öffentlich**, ohne Lizenzdatei | **Größtes Risiko.** Der gesamte Quellcode, alle Algorithmen, Pläne und Recherchen sind für jeden lesbar und kopierbar. Ohne Lizenzdatei gilt zwar „alle Rechte vorbehalten“, praktisch ist aber jede Idee offen. |
| Downloads | über öffentliche GitHub-Releases (`neueste-version`, `test-*`) | Wird das Repo privat, funktionieren die öffentlichen Download-Links nicht mehr. Die Verteilung muss vorher umziehen. |
| Urheberschaft in Git | alle 186 Commits mit Autor „Claude <noreply@anthropic.com>“ | Die Entwicklungshistorie zeigt dich nicht als Urheber. Das ist für Nachweise ungünstig. |
| Drittanbieter-Code | JUCE 8.0.15 (eingebunden mit VST3, AU, FLAC über `juce_audio_formats`); sonst kein fremder Code im Repo | überschaubar und gut lizenzierbar |
| Kennzeichnung | `COMPANY_NAME "Fractaluc"`, `BUNDLE_ID com.fractaluc.fractalkeys`, Hersteller-Code `Frcl`, Plugin-Code `Fky1`; keine Copyright-Vermerke in Dateien | Vermerke fehlen |
| Signierung | Windows unsigniert; macOS ad-hoc signiert (`codesign -s -`), nicht notarisiert | Für den Verkauf nicht ausreichend (Warnungen bei Windows SmartScreen und macOS Gatekeeper) |
| Kopierschutz | keiner | – |
| Debug-Informationen | Release-Builds, Symbole nicht gezielt entfernt | Härtung möglich |

---

## 1. Schutz des geistigen Eigentums

### 1.1 Urheberrecht und KI-Unterstützung (wichtig)
- In Österreich schützt das UrhG Computerprogramme als Sprachwerke, wenn sie eine **eigentümliche geistige Schöpfung eines Menschen** sind.
- **Rein KI-generierter Code** ist nach überwiegender Auffassung **nicht urheberrechtlich geschützt**:
  - Eine aktuelle deutsche Entscheidung (AG München, 13.2.2026) verlangt eine nachweisbar dominierende menschliche Gestaltung.
  - Die Beweislast für die Schutzfähigkeit liegt beim Urheber.
- **Folge für FractalKeys:** Der Code ist in enger Zusammenarbeit mit Claude entstanden. Wie weit er urheberrechtlich geschützt ist, hängt davon ab, wie gut **deine** schöpferischen Beiträge belegbar sind:
  - musikalische Konzepte, Spezifikationen, Auswahl und Anordnung,
  - Designentscheidungen, iterative Korrekturen, Hörtests, Presets (Hi-Tech 1 usw.).
- **Deshalb sind Geheimhaltung, Marke, Vertrag und Technik die tragenden Säulen. Das Urheberrecht allein reicht nicht.**

### 1.2 Maßnahmen
| Maßnahme | Wirkung | Aufwand/Kosten |
|---|---|---|
| **Quellcode nicht mehr öffentlich** (privates Repo) | Algorithmen werden zum **Geschäftsgeheimnis** (Schutz nach UWG, setzt „angemessene Geheimhaltungsmaßnahmen“ voraus) | kostenlos. **Aber:** CI-Kosten und Download-Umzug, siehe 3.6 |
| Lizenzdatei `LICENSE` „Proprietary – All rights reserved“ und Copyright-Kopf in jeder Quelldatei („© 2026 [dein Name] / Fractaluc. Alle Rechte vorbehalten.“) | eindeutige Rechtslage, Abschreckung | gering |
| `THIRD-PARTY-NOTICES.md` (JUCE, VST3 MIT, FLAC/BSD …) im Installer und in „Über“ | Pflicht aus MIT/BSD-Lizenzen | gering |
| **Urheberschafts-Dokumentation** | | |
| – Git-Autor künftig du selbst; Claude nur als `Co-Authored-By` | Historie zeigt dich als Verantwortlichen | sofort |
| – Commits signieren (SSH-/GPG-Signatur, an deinen GitHub-Account gebunden) | fälschungssichere Zuordnung | gering |
| – Entscheidungs- und Spezifikationsdokumente (die `docs/` sind schon sehr gut) mit Datum; Hörtest-Protokolle | belegt deine schöpferischen Beiträge | laufend |
| – Vierteljährlich ein Archiv (Quellcode + Doku) mit **qualifiziertem Zeitstempel** (RFC-3161-Dienst) oder beim Notar hinterlegen | Prioritätsnachweis „wer hatte was wann“ | gering bis mittel |
| **Marke „FractalKeys“** (und ggf. „Fractaluc“) | schützt Namen und Logo unabhängig vom Urheberrecht | Unionsmarke ab 850 € für 1 Klasse (Klasse 9 Software), + 50 € für die 2. Klasse (z. B. 42). Vorher Ähnlichkeitsrecherche. |
| Patente | Software „als solche“ und musikalische Regeln sind in Europa praktisch nicht patentierbar | **nicht empfohlen** |
| Presets und Klangmaterial | Presets als eigene Werke/Datenbank | im EULA regeln |

### 1.3 Drittanbieter-Bibliotheken (rechtliche Bewertung)
| Bestandteil | Lizenz | Bedeutung für den Verkauf |
|---|---|---|
| **JUCE 8** | doppelt lizenziert: AGPLv3 **oder** JUCE-Lizenz | Für Closed-Source-Verkauf ist eine **JUCE-Lizenz nötig**. **Starter: kostenlos bis 20 000 USD** Jahresumsatz bzw. Förderung aus JUCE-Nutzung (bei Einzelpersonen zählt nur der Umsatz mit JUCE-Produkten), **Indie: 800 USD einmalig** oder 40 USD/Monat bis 300 000 USD, Pro: 3 500 USD. Seit JUCE 8 kein Splash-Screen mehr nötig. **Aktion:** Starter-Lizenz auf juce.com registrieren, beim Überschreiten der Grenze auf Indie wechseln. |
| **VST3 SDK** (in JUCE enthalten) | seit Version 3.8 (Oktober 2025) **MIT-Lizenz** | Kommerziell frei, Copyright-Vermerk mitliefern. Name/Logo „VST“ nur nach den Steinberg-Richtlinien verwenden. Hinweis: Das in JUCE 8.0.15 gebündelte SDK prüfen; ältere SDK-Versionen standen unter Steinberg-Lizenz/GPLv3. Mit JUCE-Lizenz ist das in der Praxis abgedeckt; trotzdem vor dem Release auf eine JUCE-Version mit VST3 ≥ 3.8 aktualisieren oder den Lizenzstand dokumentieren. |
| **Audio Unit SDK** (Apple, in JUCE) | Apple-Lizenz (Apache 2.0) | unkritisch, Vermerk mitliefern |
| **FLAC** (über JUCE) | BSD-3 | Vermerk mitliefern |
| Weitere | keine | Regel: Keine GPL-/AGPL-Bibliotheken einbinden (gilt schon). Jede neue Bibliothek vorher in `THIRD-PARTY-NOTICES.md` eintragen. |
| Fremde Ideen aus der Open-Source-Recherche | nur Ideen, eigene Umsetzung | bleibt so (dokumentierte Regel) |

### 1.4 EULA (Endbenutzer-Lizenzvertrag) – Kernpunkte
- **Lizenz statt Kauf**, nicht übertragbar ohne Freigabe; Übertragung über das Kundenkonto erlauben (fair, verkaufsfördernd).
- **Nutzung:** eine Person auf bis zu **3 eigenen Geräten** (Studio-PC, Laptop, Ersatzgerät).
- **Ergebnisse gehören dem Kunden:** MIDI-Noten, Melodien und Tracks, die mit FractalKeys entstehen, sind lizenzfrei und uneingeschränkt kommerziell nutzbar. Das ist für Produzenten entscheidend.
- **Verboten:** Weitergabe, Umgehung des Kopierschutzes, Weiterverkauf der Presets als eigene Presets, Entfernen von Vermerken.
- **Rückwärtsanalyse:** nur so weit verboten, wie es das Gesetz erlaubt. Die Dekompilierung zur Herstellung von Interoperabilität ist nach EU-Recht nicht abdingbar.
- **Gewährleistung/Haftung:** gegenüber Verbrauchern nur im gesetzlich zulässigen Rahmen (KSchG); keine Haftung für Datenverlust bei leichter Fahrlässigkeit, soweit zulässig.
- **Rücktrittsrecht bei digitalen Inhalten:** Es erlischt, wenn der Kunde vor dem Download ausdrücklich zustimmt und die Kenntnisnahme bestätigt. Das muss im Checkout umgesetzt sein; der Merchant of Record übernimmt das meist.
- Rechtswahl Österreich, Verbraucherschutz des Wohnsitzlandes bleibt.
- Verweis auf Datenschutzerklärung und `THIRD-PARTY-NOTICES`.
- **Testversionen** (wie `test-engine`) bekommen einen eigenen Hinweis „Entwicklungsversion, ohne Gewähr“.

### 1.5 Externe Entwickler und Zugriffsrechte
- **Vor jedem Zugriff:** schriftlicher Vertrag mit Geheimhaltung (NDA) und **ausschließlichem, zeitlich/räumlich unbeschränktem Werknutzungsrecht** an allen Arbeitsergebnissen. Das Urheberrecht selbst ist in Österreich nicht übertragbar; die Nutzungsrechte müssen deshalb vollständig eingeräumt werden.
- **Prinzip geringster Rechte:**
  - getrennte Repos (Kern-Algorithmen, Oberfläche, Lizenz-Code),
  - nur Pull-Requests, kein Direkt-Push,
  - geschützte Zweige (`main`, `release/*`) mit Pflicht-Review,
  - 2-Faktor-Pflicht,
  - Zugriff zeitlich begrenzen und nach Projektende entziehen.
- **Lizenzserver-Schlüssel, Signatur-Zertifikate und Kundendaten:** niemals für Externe. Die Release-Pipeline mit Geheimnissen läuft in einer GitHub-„Environment“ mit Freigabe durch dich.
- **KI-Werkzeuge:** in Verträgen festhalten, welche Werkzeuge benutzt werden dürfen und dass keine fremden Code-Teile übernommen werden.

---

## 2. Technischer Kopierschutz

### 2.1 Grundsätze
1. **Echtzeit zuerst:**
   - Lizenzprüfung, Netzwerk, Kryptografie und Dateizugriffe passieren **nie im Audio-Thread**, sondern beim Laden im Nachrichten- oder Hintergrund-Thread.
   - Der Audio-Thread liest nur einen atomaren Status. Keine Sperre, keine Speicheranforderung, keine zusätzliche MIDI-Latenz.
2. **Projekte bleiben sicher:**
   - Ohne gültige Lizenz lädt jedes Projekt vollständig. Der Zustand wird weder verändert noch verworfen.
   - Kein Absturz, keine hängenden Noten.
3. **Ehrliche Kunden haben Vorrang:**
   - offline nutzbar,
   - einmal aktiviert = dauerhaft (Dauerlizenz),
   - Selbstbedienung für Geräte.
4. **Realistische Erwartung:** Jeder lokale Schutz lässt sich mit genug Aufwand knacken. Ziel ist, das einfache Kopieren und Weitergeben unattraktiv zu machen, ohne Kunden zu bestrafen.

### 2.2 Empfohlene Architektur
```
Kauf (Shop / Merchant of Record) ──► Lizenzschlüssel + Kundenkonto
Plugin (Nachrichten-Thread) ──Aktivierung (HTTPS)──► Lizenzserver
        ◄── signierte Lizenzdatei (Ed25519): Kunde, Lizenz-ID, Produkt, Funktionen,
            Geräte-Fingerabdruck (gehasht), Ausstellungsdatum, ggf. Ablauf (Abo/Test)
Plugin prüft die Signatur offline mit eingebautem öffentlichem Schlüssel → atomarer Status für den Audio-Thread
```

**Lizenzschlüssel:**
- zufällig, z. B. `FKEY-XXXX-XXXX-XXXX-XXXX`, verknüpft mit dem Kundenkonto.
- Bei Bedarf gibt es zusätzlich eine eigenständige signierte Lizenzdatei (für Offline-Kunden).

**Online-Aktivierung:**
- Ein Klick im Plugin („Aktivieren“) oder per Anmeldung im Browser.
- Der Server legt das Gerät an und liefert die gerätegebundene Lizenzdatei.
- Der private Signaturschlüssel liegt nur auf dem Server bzw. im Secret Manager.

**Geräte-Limit:** Standard 3 aktive Geräte; Selbstbedienung im Kundenportal und im Plugin („Dieses Gerät deaktivieren“).

**Geräte-Fingerabdruck:**
- Kombination aus 3 Merkmalen: Windows MachineGuid, Datenträger-Seriennummer, CPU-ID; macOS IOPlatformUUID, Seriennummer, Mac-Adresse des Hauptnetzwerks.
- Wird gesalzen und gehasht. Gültig, wenn **2 von 3** übereinstimmen.
- Damit sind kleine Hardwarewechsel kein Problem.

**Offline-Aktivierung:**
1. Das Plugin erzeugt eine Anfragedatei.
2. Der Kunde lädt sie auf einem anderen Gerät im Portal hoch.
3. Er bekommt die Lizenzdatei und zieht sie ins Plugin.

**Prüfintervall:**
- Dauerlizenz: **keine** Pflicht-Online-Prüfung.
- Abo/Test: Erneuerung alle 30 Tage mit **30 Tagen Kulanz**. Server-Ausfälle bleiben damit folgenlos.

**Ohne Lizenz (Demo):** voll spielbar, aber mit klarer, nicht destruktiver Einschränkung. Vorschlag (Entscheidung offen):
- MIDI-Export und Preset-Speichern deaktiviert,
- **oder** alle 60 s für 3 s keine Ausgabe, mit sauberem Note-Off.
- Keine Funktion verändert gespeicherte Projekte.

**Anbieter-Unabhängigkeit:**
- Im Plugin gibt es eine kleine Schnittstelle `LicenseProvider` (aktivieren, deaktivieren, Status).
- Die Lizenzdatei hat ein **eigenes** Format, das in jedem Fall prüfbar bleibt.
- Ein Anbieterwechsel betrifft dann nur den Server, nicht die Kunden.

### 2.3 Schutz vor Manipulation und Analyse
| Stufe | Maßnahme | Echtzeit-Risiko |
|---|---|---|
| Basis | Signierte Lizenzdatei (Ed25519). Kein Geheimnis im Plugin, nur ein öffentlicher Schlüssel; Fälschen ohne den Server-Schlüssel ist unmöglich. | keins |
| Basis | Release ohne Debug-Symbole: macOS `strip -x`, Windows PDB nicht ausliefern; `-fvisibility=hidden`, LTO; keine Lizenz-Texte oder Klartext-Meldungen im Binärcode | keins |
| Mittel | Mehrere verteilte, unauffällige Prüfpunkte (beim Laden, beim Export, beim Preset-Speichern, zeitversetzt), nicht nur eine `isLicensed()`-Stelle; Prüfsumme über den eigenen Code-Bereich | keins (außerhalb des Audio-Threads) |
| Mittel | Verschleierung (Obfuscation) **nur** des Lizenz-Codes (z. B. String-Verschlüsselung, Kontrollfluss-Verschleierung zur Compile-Zeit) | keins, solange der Audio-Pfad unberührt bleibt |
| Hoch | PACE Fusion / iLok (kommerzieller Wrapper mit Anti-Debug) | gering, aber Kosten und Kundenhürde (siehe Kapitel 5) |
| **Nicht empfohlen** | EXE-Packer/Virtualisierer (z. B. VMProtect/Themida) über das ganze Plugin | Gefahr von Virenscanner-Fehlalarmen, DAW-Abstürzen und CPU-Spitzen |

**Kritische Algorithmen** (Melody Engine, Bewerter, Akkord-Intelligenz):
- Der beste Schutz ist, dass der **Quellcode privat** bleibt.
- Im Binärcode ohne Symbole sind sie nur mit großem Aufwand nachzuvollziehen.
- Zusätzlich lassen sich Profil-Gewichte und Tabellen als verschlüsselte Ressource laden (Entschlüsselung beim Start, nicht im Audio-Thread).

---

## 3. Sichere Release-Infrastruktur

### 3.1 Trennung Entwicklung ↔ Release
- **Zweige:** `dev/*` und Test-Downloads `test-*` (als Vorabversion markiert) gegenüber `main` bzw. `release/x.y`. Offizielle Releases nur von `release/*` mit Tag und Freigabe.
- **Getrennte Identität für Entwicklungs-Builds:** Name „FractalKeys DEV“ und eigener Plugin-Code (z. B. `FkyD`). Dann können Test- und Kaufversion parallel installiert sein, ohne sich zu überschreiben.
  - **Nachteil:** Projekte mit der Test-Version öffnen dann nicht mit der Kaufversion. Deshalb erst ab dem kommerziellen Start (Entscheidung offen).
- **Versionsnummer:** sichtbar im Plugin (Fenster und „Über“), mit Commit-Kennung. Entwicklungs-Builds erkennbar markiert.

### 3.2 Code-Signierung
| Plattform | Lösung | Kosten | Hinweis |
|---|---|---|---|
| macOS | Apple Developer Program → „Developer ID Application/Installer“, Notarisierung, Stapling | 99 USD/Jahr, Notarisierung ohne Zusatzkosten | Pflicht, sonst blockiert Gatekeeper. Ersetzt den heutigen `xattr -cr`-Umweg. |
| Windows | **Azure Artifact Signing** (früher Trusted Signing) | 9,99 USD/Monat Basic | Öffentliche Signatur nur für **Organisationen** in der EU; **Einzelpersonen nur in USA/Kanada.** Als Einzelunternehmer in Österreich derzeit wahrscheinlich nicht möglich. |
| Windows | OV- oder IV-Code-Signing-Zertifikat (z. B. SSL.com, Sectigo) mit Cloud-Signierung (eSigner) für CI | ab ca. 65–220 USD/Jahr, dazu Cloud-Signatur-Gebühren | Seit März 2026 maximal ca. 15 Monate Laufzeit; mit Zeitstempel bleiben Signaturen gültig |
| Installer | Windows: Inno Setup (kostenlos), signiert. macOS: `pkg` (productbuild), signiert und notarisiert | 0 | Installiert VST3/AU an die richtigen Orte, mit Deinstallation |

### 3.3 Signierte Updates
- Das Plugin prüft höchstens einmal täglich und nur im Hintergrund eine **signierte** Update-Info (Ed25519), dann einen Hinweis „Version x.y verfügbar“.
- Kein automatisches Installieren innerhalb der DAW. Der Download läuft über die Website oder den Merchant of Record.

### 3.4 Lizenzinformationen speichern
- **Ablage:**
  - Windows: `%APPDATA%\Fractaluc\FractalKeys\license.fkl`.
  - macOS: `~/Library/Application Support/Fractaluc/FractalKeys/license.fkl`.
- Die Datei ist signiert, also manipulationssicher. Sie enthält **kein Geheimnis**, deshalb ist keine Verschlüsselung nötig.
- Projekte und Presets enthalten **keine** Lizenzdaten. So kann ein geteiltes Projekt keine Lizenz weitergeben.

### 3.5 Schlüssel und Zugangsdaten
- Private Signaturschlüssel (Lizenz, Updates) liegen im Secret Manager des Lizenzanbieters oder in einem Hardware-Token. Kopien liegen offline (verschlüsselter USB-Stick an zwei Orten).
- **Nie** im Repository: Code-Signing-Zugang nur als GitHub-Secret in einer geschützten „release“-Environment (Freigabe durch dich).
- Server- und API-Schlüssel des Shops nur serverseitig, nie im Plugin.
- Für alle Konten gilt 2-Faktor (GitHub, Apple, Shop, Domain, E-Mail).

### 3.6 Folgen eines privaten Repos (vor der Umstellung lösen)
1. **CI-Kosten:** Auf privaten Repos ist GitHub Actions nicht mehr unbegrenzt kostenlos. Der Free-Plan enthält 12 USD Guthaben pro Monat; danach kostet macOS 0,062 USD/Minute und Windows 0,010 USD/Minute.
   - **Schätzung:** Ein heutiger Lauf braucht etwa 55–60 Mac-Minuten und etwa 30 Windows-Minuten, also rund **3,7 USD pro Lauf**. Bei etwa 30 Läufen im Monat sind das ungefähr **100 USD/Monat**.
   - **Gegenmittel:**
     - Mac-Jobs nur bei Release/Freigabe, die Tests auf Linux,
     - oder ein eigener Runner auf deinem MacBook (kostet seit März 2026 0,002 USD/Minute Plattformgebühr).
2. **Downloads:** Release-Assets privater Repos sind nicht öffentlich. Lösung:
   - Kaufversion über den Shop/Merchant of Record,
   - Test-Downloads über ein separates **öffentliches Download-Repo ohne Quellcode** oder einen privaten Link.

---

## 4. Benutzerfreundlichkeit

| Situation | Lösung |
|---|---|
| Offline-Studio | Offline-Aktivierung per Datei; Dauerlizenz ohne Pflicht-Prüfung |
| Hardwarewechsel | Fingerabdruck „2 von 3“; sonst Selbstbedienung: altes Gerät im Portal freigeben |
| Neuinstallation | Derselbe Rechner wird wiedererkannt und zählt nicht doppelt; Lizenzdatei-Backup erlaubt |
| Computerwechsel | im Plugin „Deaktivieren“ oder im Portal; unbegrenzte Wechsel, nur die gleichzeitige Zahl (3) ist begrenzt |
| Serverausfall | Dauerlizenzen arbeiten offline weiter; Abo/Test mit 30 Tagen Kulanz; Neuaktivierung zur Not per Support-Lizenzdatei |
| Verlorene Aktivierungen (Gerät kaputt) | Selbstbedienung „alle Geräte zurücksetzen“ einmal pro Monat, sonst Support |
| Firmenende/Anbieterwechsel | Versprechen im EULA: Fällt der Lizenzdienst endgültig weg, gibt es ein Update ohne Aktivierungspflicht für Dauerlizenzen (stärkt das Vertrauen) |
| Datenschutz (DSGVO) | Datensparsam: E-Mail, Lizenz, gehashter Fingerabdruck, optional Gerätename. Keine Nutzungs-Telemetrie ohne Einwilligung. Datenschutzerklärung, Auftragsverarbeitungsvertrag mit dem Anbieter, möglichst EU-Hosting; Löschung auf Anfrage. |

---

## 5. Kommerzielle Lizenzmodelle und Anbieter

| Lösung | Kosten | Laufend | JUCE/VST3 | Win/Mac | Wartung | Unabhängigkeit | Bemerkung |
|---|---|---|---|---|---|---|---|
| **Moonbase** (Audio-spezifisch, Merchant of Record) | keine Grundgebühr | 5 % + 1 € pro Bestellung (inkl. MwSt.-Abwicklung); +1 % Karten außerhalb EWR/USD, +1,5 % PayPal; Lizenzprüfungen: 10 000/Monat frei, dann 5 € je 10 000 | eigenes JUCE-Modul (Aktivierung, Test, Geräte) | ja | gering | mittel (Kundenkonten dort; mit eigenem Lizenzformat-Adapter abmildern) | Shop, Lizenzen, Steuern, Affiliate in einem. Für Einzelentwickler am wenigsten Aufwand. |
| **Paddle / Lemon Squeezy** (MoR) + eigener Lizenzserver | keine Grundgebühr | 5 % + 0,50 USD pro Verkauf; Server ca. 5–10 €/Monat | eigener Code (JUCE `OnlineUnlockStatus`/RSA oder Ed25519) | ja | mittel–hoch (Server, Sicherheit selbst) | **hoch** | volle Kontrolle, aber mehr Pflege |
| **Keygen** (Lizenz-API) + MoR | Dev-Stufe kostenlos (bis 100 aktive Nutzer), dann Monatsstufen | Monatsgebühr + MoR-Gebühr | C/C++-fähig über REST, kein offizielles JUCE-Modul | ja | mittel | **hoch** (Community Edition selbst hostbar) | stark für Offline-Lizenzdateien |
| **Keyzy** (Audio-spezifisch) | ab ca. 24 USD/Monat | Monatsgebühr | C++-Bibliothek mit JUCE-Anleitung | ja | gering–mittel | mittel | kleiner Anbieter, Langfristigkeit prüfen |
| **PACE iLok** | Start-up-Programm 2 000 USD für ein Jahr (Firmen < 3 Jahre, < 75 000 USD Umsatz); danach Standard-Tarif | jährlich + ggf. pro Aktivierung | Wrapper/Fusion für JUCE | ja | gering (PACE pflegt) | niedrig | stärkster Schutz, Industriestandard. Viele Produzenten haben iLok bereits; manche meiden iLok-Produkte. Kostet bei kleinem Umsatz viel. |
| **Gumroad** | – | 10 % + Gebühren | Lizenzschlüssel-API, sonst selbst | ja | mittel | mittel | teuer, wenig Plugin-Komfort |
| **Komplett selbst** (eigener Shop + Stripe) | – | 2,9 % + 0,30 USD | selbst | ja | **hoch** (Umsatzsteuer in der EU/OSS, Rechnungen, Betrugsabwehr selbst) | höchste | für den Start nicht empfohlen |

**Empfehlung:**
- **Start:** **Moonbase**.
  - Keine Fixkosten, Steuern in allen Ländern erledigt, fertiges JUCE-Modul, Geräteverwaltung und Selbstbedienung, für Audio-Plugins gebaut.
  - Dazu eine eigene, kleine `LicenseProvider`-Schicht und ein dokumentierter Exit-Plan: Kundenliste und Lizenz-IDs regelmäßig exportieren.
- **Ab etwa 20 000 USD Umsatz/Jahr:** JUCE Indie (800 USD) und eine Überprüfung von Moonbase gegen Paddle + Keygen.
- **iLok** nur, wenn Raubkopien nachweislich ein großes Problem werden oder große Händler es verlangen.

---

## 6. Umsetzungsplan mit Sicherheitsstufen

| Stufe | Inhalt | Priorität | Kosten (ca.) | Abhängig von |
|---|---|---|---|---|
| **S0 – Sofort** | Entscheidung: Repo privat. Davor: CI-Kostenplan (Mac-Jobs reduzieren oder eigener Runner) und Download-Umzug (öffentliches Download-Repo ohne Code). `LICENSE` (proprietär), Copyright-Köpfe, `THIRD-PARTY-NOTICES.md`. Git-Autor = du, signierte Commits. 2-Faktor überall. Secrets-Check (keine Schlüssel im Repo – heute keine vorhanden). | **sehr hoch** | 0–100 €/Monat CI | – |
| **S1 – Rechtliche Basis vor dem Verkauf** | JUCE-Starter-Lizenz registrieren. Markenrecherche + Unionsmarke „FractalKeys“ (Klasse 9 + ggf. 42). EULA, Datenschutzerklärung, Impressum/AGB mit Anwalt. Verträge/NDA-Vorlage für Externe. Zeitgestempeltes Quellcode-Archiv. | hoch | Marke 850–900 € Amtsgebühr; Anwalt nach Angebot | S0 |
| **S2 – Release-Infrastruktur** | Apple Developer Program, Notarisierung; Windows-Zertifikat (OV/IV) mit Cloud-Signatur in CI; Installer (Inno Setup, pkg). Release-Builds ohne Symbole, Versionsanzeige. Getrennte Release-Pipeline mit Freigabe. Signierte Update-Info. | hoch | 99 USD/Jahr + 65–220 USD/Jahr + Signierdienst | S0 |
| **S3 – Lizenzierung** | Anbieter wählen (Empfehlung Moonbase). `LicenseProvider`-Schicht, Aktivierung im Nachrichten-Thread, atomarer Status, Demo-Modus, Offline-Aktivierung, Geräteverwaltung. Tests: Echtzeit unverändert (Bench), Projekte laden ohne Lizenz, keine hängenden Noten. | hoch (vor Verkauf) | MoR-Gebühren pro Verkauf | S1, S2 |
| **S4 – Härtung** | Verteilte Prüfpunkte, Verschleierung des Lizenz-Codes, Integritätsprüfung, verschlüsselte Ressourcen für Profile. Suche nach Raubkopien (Foren/Torrent), DMCA-Vorlage. | mittel | gering | S3 |
| **S5 – Optional** | iLok/PACE, wenn nötig; eigener Lizenzserver bei großem Wachstum | niedrig | ab 2 000 USD/Jahr | S3 |

**Reihenfolge mit der Entwicklung:**
- S0 und S1 sind unabhängig vom Code und können sofort laufen; nur die Repo-Umstellung wartet auf die zwei Vorarbeiten.
- S2/S3 kommen in ein eigenes Arbeitspaket auf einem eigenen Zweig (`dev/licensing`). Sie berühren den Audio-Pfad nicht.

---

## 7. Risiken

| Risiko | Wahrscheinlichkeit | Wirkung | Gegenmaßnahme |
|---|---|---|---|
| Quellcode bereits öffentlich gewesen (Forks/Kopien möglich) | bereits eingetreten (0 Forks, aber Klone nicht ausschließbar) | mittel | Repo jetzt privat, künftige Engine-Phasen nur noch privat; Marke + Vorsprung durch Weiterentwicklung |
| Schwacher Urheberrechtsschutz wegen KI-Anteil | mittel | mittel | Geheimhaltung, Marke, Vertrag, Dokumentation deiner Beiträge |
| Kopierschutz geknackt | hoch (bei Erfolg) | gering–mittel | Fokus auf faire Preise, Updates, Kundenkonto-Vorteile; Härtung S4 |
| Kopierschutz stört Kunden | mittel | hoch | Offline, 3 Geräte, Selbstbedienung, Kulanz, kein Dongle-Zwang |
| Echtzeit-Störung durch Lizenzcode | gering | hoch | Prüfung nie im Audio-Thread; Bench-Grenzen; MIDI-Tests |
| Anbieter-Abhängigkeit/-Ausfall | gering–mittel | mittel | `LicenseProvider`, eigenes Dateiformat, Exit-Versprechen, Datenexport |
| JUCE-Umsatzgrenze überschritten ohne Upgrade | mittel | mittel | Umsatz beobachten, Indie rechtzeitig kaufen |
| Windows-Signatur für Einzelperson schwierig | mittel | mittel | OV/IV-Zertifikat oder Gründung (z. B. e.U./GmbH) prüfen |
| DSGVO-Verstöße | gering | mittel | Datensparsamkeit, AV-Vertrag, Datenschutzerklärung |

---

## 8. Entscheidungen für dich

1. **Repo privat machen**, sobald CI-Kosten und Download-Weg gelöst sind? (Empfehlung: ja, möglichst bald.)
2. **Anbieter:** Moonbase (Empfehlung), Paddle + eigener Lizenzserver, oder iLok.
3. **Demo-Modus:** Export/Speichern sperren **oder** periodische Pause.
4. **Gerätezahl:** 3 (Empfehlung) oder 2.
5. **Unternehmensform:** als Einzelperson verkaufen oder vorher z. B. ein e.U./GmbH. Das betrifft Windows-Signatur, Haftung und Steuern; Beratung bei Steuerberatung.
6. **Getrennte DEV-Identität** der Testversionen ab dem kommerziellen Start: ja/nein.

## Quellen
- JUCE 8 Lizenzstufen und Preise: forum.juce.com („Amendments to the JUCE EULA for JUCE 8“), soundonsound.com
- VST 3 unter MIT-Lizenz seit 3.8: steinbergmedia.github.io (VST 3 License), Steinberg-Pressemitteilung 29.10.2025
- Moonbase-Preise: moonbase.sh/pricing
- Keygen-Tarife: keygen.sh/pricing
- PACE Start-up-Programm: paceap.com (iLok Licensing Pricing)
- Paddle-Gebühren: paddle.com/pricing
- Azure Artifact Signing (Verfügbarkeit, Preis): learn.microsoft.com, azure.microsoft.com
- OV-Code-Signing: ssl.com, ssldragon.com
- Apple Developer Program: developer.apple.com
- Unionsmarke-Gebühren: EUIPO-Gebührenverordnung (u. a. ihk.de, ra-plutte.de)
- KI-Code und Urheberrecht: AG München 13.2.2026 (142 C 9786/25), beck-aktuell.de, derstandard.at
- GitHub-Actions-Abrechnung: docs.github.com
