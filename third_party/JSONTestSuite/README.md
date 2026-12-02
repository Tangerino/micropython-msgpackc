# JSONTestSuite (partial copy)

The `y_*.json` (95 files, valid JSON: every parser must accept them) and
`i_*.json` (35 files, implementation defined) test cases of
[JSONTestSuite](https://github.com/nst/JSONTestSuite) by Nicolas Seriot
("Parsing JSON is a Minefield"), copied unchanged from its `test_parsing/`
directory at commit `1ef36fa01286573e846ac449e8683f8833c5b26a` (2024-11-22).
MIT licensed: see [LICENSE](LICENSE).

`tests/host/test_json_corpus.py` uses them as MessagePack round-trip data.
The `n_*.json` files (invalid JSON) only test a JSON text parser and were
left out. This is a copy rather than a git submodule because the repository
is about 90 MB, mostly parser binaries.

The files are byte-exact (`-text` in `.gitattributes`): some have no final
newline, and some `i_` files are deliberately not UTF-8.
