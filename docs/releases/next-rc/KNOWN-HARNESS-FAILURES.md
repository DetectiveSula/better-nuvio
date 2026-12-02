# Pre-existing harness limitations

These are separate from the namesake/AIO feature integration checks.

1. `tests/player_identity524_guards.sh` fails to link because its fixture lacks `nv_identity_scrobble_alvo`. The full host application build links successfully.
2. `tests/addonslista.sh` reports 14 channel/retry/timeout expectation failures. The same 14 failure messages were reproduced with the AIO response guard removed. A disabled-TMDB fixture stub supplies the previously missing test-only `desc_chave_tmdb_reserva` symbol so these baseline assertions can run.

Do not report these harnesses as passing or as new identity regressions. They remain separate maintenance work; no Samsung device testing is needed to address them.
