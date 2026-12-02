# Pending tests

Programs that are correct but need another member's section before they parse.
`tests/run_tests.sh` does not run this folder. After the section they depend on
is merged, move each file into `tests/valid/` (or `tests/invalid/`) and run `make test`.

| File | Waits on | Why |
|---|---|---|
| `m2_member_access.pz` | M4 (`postfix`, `call`) | Reading `obj.attr`, `a.b.c`, `obj.method()` and `my.x` needs the real `postfix`; the M2-1 stub only has `IDENT`, `call` and `'(' expr ')'`. |
