# tmnt-port, with the TMNT × Simpsons crossover

A fork of [cheviman's tmnt-port](https://github.com/cheviman/tmnt-port), the native port of Konami's 1989
*Teenage Mutant Ninja Turtles* arcade game, carrying the game code of the crossover mod
[visions85/simpsons-tmnt](https://github.com/visions85/simpsons-tmnt): Marge, Homer, Bart and Lisa as
characters, eight players, all eight Simpsons stages, enemies from each game in the other's stages, The Simpsons
itself in its World and Japanese versions, the Japanese version's features as switches, and more.

The branch `mod` is cheviman's `main` with the mod's changes as commits on top.

**No game data is included.** Everything is made on your machine from your own ROMs.

## Setting it up

Use the mod's repository, [visions85/simpsons-tmnt](https://github.com/visions85/simpsons-tmnt): its `setup.sh`
fetches this engine at the right commit, extracts both games' data from your ROMs, converts the Simpsons'
characters and stages, and builds everything. Built on its own, this repository gives cheviman's games with the
mod's code but none of the Simpsons' data, so they play as the turtles alone.

The Simpsons' decompilations are submodules in `games/`:
[visions85/simpsons-decomp-mod](https://github.com/visions85/simpsons-decomp-mod) (the World version, with the
Japanese features) and [visions85/simpsonsj-decomp](https://github.com/visions85/simpsonsj-decomp) (the Japanese
version).

cheviman's own README, for the port itself (its platforms, controls and build), is
[README.upstream.md](README.upstream.md).

## Credits and legal

The port and the decompilations are Sebastian Toyos's ([cheviman](https://github.com/cheviman)), under the BSD
3-Clause License (`LICENSE`); the mod's changes are under the same terms. The games, their characters and their
data belong to their owners. This project is not affiliated with Konami or with either game's licensors.
