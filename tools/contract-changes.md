# 契約ベースライン変更履歴

`contract-check.sh --generate` による `contract-manifest.txt` の
再生成のうち、変更分類（interface-spec §7.1）を伴ったものの記録。
分類 B／C の再生成はここへの追記が必須であり、`--generate` が
自動で追記する。分類 A（追加のみ）の再生成は記録なしで通る。

| 日時 | 分類 | 承認者 | 変更行数 | メモ |
|---|---|---|---|---|
| 2026-11-26 05:50 JST | B | muse | 1 | SCED/MCED共通核の切り出し（edcore.inc化、ロードマップ73）: SCEDのbuf_resetバグ（b_flcnt未リセット）をMCED側の堅牢版で正本化し、テキストバッファ管理＋表示層を src/edcore.inc へ共通化。SCEDバイナリが+5バイト変化したため build/sced.bin のHASHが変わる。MCEDバイナリはバイト同一でHASH不変。正本（ourobo-ros）側の契約再生成と対。 |
| 2026-12-02 04:36 JST | B | asa2yoru | 2 | roadmap 79 device descriptor stage 1 (public excerpt): IOCS seat 31 MINFO on all machines, templates 32 entries = 96 bytes, offsets +194; dir_init writes descriptor header (+4=2) |
| 2026-12-02 JST | B | asa2yoru | 2 | Roadmap 50 (public excerpt): X1 two-stage boot; SIZE build/tapeos-shell.bin 7936 -> 8192 (standard-base placement limit, spec 6) and SIZE build/bootstub.bin 7936 added; no HASH/IOCS/EQU changes (shell body byte-identical) |
| 2026-12-03 JST | B | asa2yoru | 9 | Roadmap 68 FS1 (public excerpt): FS1 file layer in shell/EDAS/NEWASM/SCED and the other tools; DEL/REBUILD added; SIZE build/tapeos-shell.bin 8192 -> 9216 (standard base is now 0x1C00, spec 6); IOCS template offsets shifted by shell growth (X1 4677 -> 5733, 4800 4654 -> 5710); template bytes unchanged |
| 2026-12-04 JST | B | asa2yoru | 3 | Roadmap 56 (public excerpt): Hu-BASIC format added to the foreign-format layer; HASH build/fdir.bin, build/fcopy.bin, build/fnew.bin changed; no IOCS/EQU/TEXT/SIZE changes |
| 2026-12-08 14:25 JST | B | asa2yoru | 2 | roadmap 82 correction: IOCS template offsets shifted +70 on both X1 monitors (arg_build/i_argadr precede the template); offsets updated to the measured 33-entry JP runs, template length 96->99 |
| 2026-12-10 16:00 JST | B | asa2yoru | 2 | Roadmap 173 (provisional cursor blink): IOCS template offsets +9 on both X1 monitors (GETLIN/KEYIN blink glue precedes the template); JP-run hashes updated to the measured values. X1 shell 9122->9131 bytes (cap 9216 unchanged); the blink unit lives inside the reserved cursor seat. Repository subset of the development manifest change of the same date. |
| 2026-12-10 19:05 JST | B | asa2yoru | 2 | Roadmap 175 (GETLIN in-line editing): the GTLEDIT engine glue in the shell (boot-time engine load, GETLIN seat-state dispatch) precedes the IOCS template on both X1 monitors; template offsets +81 (shell 5812 -> 5893, 4800 5789 -> 5870) and the JP-run hashes updated to the measured values. X1 shell 9131 -> 9212 bytes (cap 9216 unchanged); the engine itself is the separate GTLEDIT file (350 bytes of code in a 352-byte seat image) loaded at boot, not part of the monitor binary. Repository subset of the development manifest change of the same date. |
| 2026-12-10 20:30 JST | B | asa2yoru | 1 | Roadmap 126 (NEWASM command-line arguments): build/newasm.bin HASH refreshed (7939 -> 8030 bytes; +91 for the arglib-based argument path in na_start - launched as g 4000 <src> [out] the prompts are skipped and the assemble runs unattended, no arguments keeps the SRC:/OUT: prompts). Repository subset of the development manifest change of the same date. |
| 2026-12-10 23:21 JST | B | asa2yoru | 2 | Roadmap 163-S1 (shell separation: interface definition + source split): IOCS template grows 33 -> 36 entries (seat 33 SHLSVC = shell service table registration, seats 34-35 reserved stubs); template length 99 -> 108 bytes on both X1 monitors; offsets move with the code before the template (shell 5893 -> 5700, 4800 5870 -> 5677) and the JP-run hashes updated to the measured values. X1 shell 9212 -> 9187 bytes (cap 9216, 29 bytes spare), tape-4800 6500 -> 6472. Repository subset of the development manifest change of the same date. |
