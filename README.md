# Card Collector

Collectible card packs for Fallout 4 (F4SE plugin + light ESP): buy or find packs, open them, collect every card. Seven
rarities, cards that move (MP4), any number of cards and sets from plain folders.

One DLL for Old-gen (1.10.163), Next-gen and Anniversary Edition (Dear-Modding CommonLibF4, Address Library).

## Where things are

| | |
|---|---|
| `src/Cards.*` | the sets on disk, rarities, what a pack holds, the collection (no game code) |
| `src/Etch.*` | the engraving on SSR, UR and LR cards, made from each card's own picture |
| `src/View.*` | everything the player sees: opening a pack, the collection (Dear ImGui draw lists, no game code) |
| `src/Wrapper.*` | paints each set's pack texture (color, name, emblem, count) for the model in the world; `tests/wrapper.sh` shows one without the game |
| `src/Overlay.*` | runs the view in the game: Present, keyboard, mouse, controller, fonts (from Manga Reader) |
| `src/Game.*` | packs in shops, containers and lying about, opening them, prices, the save, Papyrus |
| `src/Pictures.*`, `src/Video.*`, `src/Sounds.*` | card pictures, moving cards (`Media`, `Audio`: Real Videos' player), sounds |
| `tools/make_esp.py` | writes `CardCollector.esp` |
| `tools/make_art.py`, `make_sounds.py`, `make_nif.py` | the card back, foil, world textures; sounds; the pack's model |
| `tools/make_lang.py` | writes `en.json` from `src/Strings.inc` |
| `tools/preview` | draws the real screens without the game |
| `papyrus/` | `CardCollector.OpenPack(...)` and friends, for other mods too; the perk's "Open" |

## Adding things

- **Cards, sets**: files only, see `dist/Data/CardCollector/How to add cards.txt`.
- **Shops, containers, spots in the world**: the lists in `src/Forms.h`.
- **A rarity**: `Rarity`, `kCodes` and `kLong` (Cards), `RarityColor` (View), its rate (Settings) and its name (Strings.inc).

## Building

GitHub Actions builds it (`xmake build CardCollector`, Caprica for the scripts); the package goes to the `dist` branch and the
run's artifacts. Tests: `sh tests/run.sh`.

GPL-3.0 with CommonLibF4's Modding Exception and Linking Exception (LICENSE.txt, EXCEPTIONS.txt). Third-party code and
fonts: THIRD-PARTY-NOTICES.txt.
