## Nytt i 1.4.0

En ny oppstartsskjerm, færre filer i Windows og en kontroll av språkfiler.

- **En ny oppstartsskjerm**: et neonskilt som tennes bit for bit ved oppstart, med en hyllest til Ciro, som skapte EmuLoader. Det tennes ved den første oppstarten hver dag. Originalens bilder er der fortsatt (**Menyen Alternativer > Tilpass oppstartsskjermen**).
- **Færre filer i Windows**: Qt og de andre bibliotekene ligger nå inne i `EmuLoader-ReLoaded.exe`. Bare videospilleren, `mpv-2.dll`, ligger fortsatt ved siden av. Første gang denne versjonen starter etter en oppdatering, flytter den de gamle DLL-filene til mappen `previous-version`.
- **Hjelp > Kontroller en språkfil** (for oversettere): viser de oversatte tekstene som er for lange for plassen de har, og kan lagre et bilde av hvert vindu. Den erstatter `langcheck.exe`.
- **Linux**: veiledningen sier nå hvor MAME er i Fedora, og hvor ROM-ene dine skal ligge der.
