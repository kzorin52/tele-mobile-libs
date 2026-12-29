# tele-mobile-libs

the libraries [tele-mobile](https://github.com/kzorin52/tele-mobile) changes. every library has its own branches, with its original history underneath:

| branch | what it is |
|---|---|
| `<library>/tele-base` | the library as tele uses it: the version tdesktop pins, plus tele's patches. generated, don't edit. only for libraries tele patches |
| `<library>/mobile` | the same plus the changes for phones. work happens here |

tele-mobile clones these as submodules, so you don't need this repository on its own. how to change a library is in tele-mobile's `docs/mobile.md`.
