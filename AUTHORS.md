# Authors & Contributors

This project is maintained by the open-source printing community.

---

## Maintainers & Suite Contributors

- **Ankit Kumar Singh ([@ankitsingh99](https://github.com/ankitsingh99))**
  - Author and maintainer of the Universal Ricoh DDST/GDI/LHPL Suite (`rastertoricohddst`, `rastertoricohlhpl`, `rastertoricohgdi`, `ricoh-scan`).
  - Added multi-model PPD library (SP 100, 110, 150, 200, 210, 210SU, 230, 310 series), native LHPL filter (`rastertoricohlhpl`), Binary GDI filter (`rastertoricohgdi`), RtScan multifunction scanner subsystem (`ricoh-scan`), auto printer & scanner detection, hardware duplexing, and multi-tray support.
  - Built automated multi-platform installers, macOS sandbox root permissions setup, and cross-platform CI pipelines.

---

## Technical Acknowledgements & Prior Art

- **Alexey ([@madlynx](https://github.com/madlynx))**: For pioneering open-source DDST protocol analysis and documentation in the `ricoh-sp100` project.
- **Markus Kuhn**: For creating `jbigkit` (`libjbig`), the open-source ITU-T T.82 JBIG1 bi-level image compression library used to encode the raster streams.
- **Oleh Sokhan ([@o-sokhan](https://github.com/o-sokhan))**: For macOS `cgpdftoraster` margin padding (`pad_to_page`, verified on SP 203SFNw), JBIG OOM job abort handling, legacy SP 200 PPD collision fix, and DDST paper sizes (A5, A6, JIS B5, Executive).
- **Hongbin Yu ([@glamic](https://github.com/glamic))**: For extending and verifying native LHPL support on Lenovo LJ2268 (macOS Apple Silicon ARM64).
- **Keith Leong ([@keithubyte](https://github.com/keithubyte))**: For verifying Lenovo LJ2268 on Linux (Ubuntu 26.04 x86_64) and contributing the `rastertoricohlhpl` A5 physical page size & centering patch ([#9](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/issues/9)).
- **Maxim ([@maxrys](https://github.com/maxrys))**: For the Ricoh SP 150SU compatibility report and official macOS `.app` filter workaround.
- **The OpenPrinting & CUPS Project**: For maintaining the Linux and macOS standard printing stacks and documentation.
- **Artificial Intelligence (AI) Assistance**: Utilized in protocol analysis, codebase modernization, multi-model extrapolation, and documentation structuring.

---

## Hardware Testing Scope

- Physical verification was performed on the **Ricoh SP 150 / SP 150SU** (`@maxrys`), **Ricoh SP 200**, **Ricoh SP 203SFNw** (`@o-sokhan`), and **Lenovo LJ2268** (macOS ARM64 `@glamic`; Ubuntu 26.04 Linux `@keithubyte`).
- Compatibility for additional models is extrapolated from DDST/GDI wire protocol specifications. Community feedback, error reports, and hardware testing results are welcome in [GitHub Discussions](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/discussions).

