# Hand decisions for p85.py (3840 -> 3850), with the evidence in a comment.
# The protection stubs the judge left "weak:gap-guess": each confirmed by EVERY caller (build/port3850/thunk73.py:
# the new call / jmp at each mapped caller lands on the guess), kStatusLoad by the Status vtable's slot 10 (+0x50).
# The protected call sites / returns: build/port3850/prot73.py (k-th call to the mapped callee, counts equal) and
# protpat84.py (the timer returns, byte windows). Applied to src by pins85.py; listed here for tests85.py.
STUBS = {0x1AB7E40: 0x1AB7D30, 0x235FFB0: 0x235FEA0, 0x23E5650: 0x23E5540, 0x254EE80: 0x254ED70,
         0x269CCE0: 0x269CBD0, 0x26A38E0: 0x26A37D0, 0x2B38940: 0x2B38850, 0x2B7C140: 0x2B7C050,
         0x2C6D950: 0x2C6D860, 0x2C6F3F0: 0x2C6F300, 0x2C84CB0: 0x2C84BC0, 0x2D52DC0: 0x2D52CD0,
         0x2F7E420: 0x2F7E330, 0x2FC6490: 0x2FC63A0, 0x300E390: 0x300E2A0}
PROTECTED = {0xE2874B0: 0xEAA60C0, 0xE2874B5: 0xEAA60C5, 0xB7D9D93: 0xBD1212A, 0xB7D9D98: 0xBD1212F,
             0xE23E2F0: 0xEA45E57, 0xE23E2F5: 0xEA45E5C, 0xE5A2578: 0xEDA6164, 0xE5A257D: 0xEDA6169,
             0xE2C96CD: 0xEAE7C9D, 0xE59BE9A: 0xED975CA, 0xE59F5CF: 0xED9A79F, 0xE5A019F: 0xED9CFAF,
             0x1A2E99C: 0x1A2E88C}
OVERRIDES = {'native': {**STUBS, **PROTECTED}, 'layer': {}}
SKIP = {'native': set(), 'layer': set()}
