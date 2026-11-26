# Authors & Contributors

This project is maintained by the open-source printing community.

---

## Maintainers & Suite Contributors

- **Ankit Kumar Singh ([@ankitsingh99](https://github.com/ankitsingh99))**
  - Author and maintainer of the Universal Ricoh DDST/GDI/LHPL Suite (`rastertoricohddst`, `rastertoricohlhpl`).
  - Added multi-model PPD library (SP 100, 110, 150, 200, 210, 230, 310 series), native LHPL filter (`rastertoricohlhpl`), auto printer detection, hardware duplexing, and multi-tray support.
  - Built automated multi-platform installers, macOS sandbox root permissions setup, and cross-platform CI pipelines.

---

## Technical Acknowledgements & Prior Art

- **Saruar Ryskaliyev ([@saruar-ryskaliyev](https://github.com/saruar-ryskaliyev))**: For reverse-engineering the Ricoh RtScan USB scanner wire protocol for the Ricoh SP 210SU MFP and analyzing the binary GDI (`GDIJ`/`GJET`/`GDIP`/`GDIB`) protocol packet framing.
- **Alexey ([@madlynx](https://github.com/madlynx))**: For pioneering open-source DDST protocol analysis and documentation in the `ricoh-sp100` project.
- **Markus Kuhn**: For creating `jbigkit` (`libjbig`), the open-source ITU-T T.82 JBIG1 bi-level image compression library used to encode the raster streams.
- **The OpenPrinting & CUPS Project**: For maintaining the Linux and macOS standard printing stacks and documentation.
- **Artificial Intelligence (AI) Assistance**: Utilized in protocol analysis, codebase modernization, multi-model extrapolation, and documentation structuring.

---

## Hardware Testing Scope

- Physical verification was performed on the **Ricoh SP 200**.
- Compatibility for additional models is extrapolated from DDST/GDI wire protocol specifications. Community feedback, error reports, and hardware testing results are welcome in [GitHub Discussions](https://github.com/ankitsingh99/ricoh-universal-ddst-driver/discussions).

