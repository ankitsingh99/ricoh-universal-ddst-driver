# Device Compatibility Registry (`registry/devices.json`)

Evidence levels (mandatory for every entry):

| Level | Meaning |
| :--- | :--- |
| `E0_UNVERIFIED` | Candidate inferred from family/OEM relationship; not tested. |
| `E1_PROTOCOL_INFERRED` | Protocol implementation/spec exists; no physical test reported. |
| `E2_COMMUNITY_REPORTED` | User reports success, but evidence is incomplete or not reproduced. |
| `E3_PHYSICALLY_VERIFIED` | Reproducible physical print/scan test with OS, connection & reference recorded. |
| `E4_INDEPENDENTLY_REPRODUCED` | Second independent tester reproduced the result. |

Validate anytime with:
```bash
python3 tests/test_registry.py
```
