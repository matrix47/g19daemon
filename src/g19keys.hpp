#ifndef G19KEYS_HPP
#define G19KEYS_HPP

// Key bitmasks passed to PluginInterface::lKeys() and mKeys().
// Part of the installed plugin SDK.
enum G19Keys {
    G19_KEY_G1 = 1 << 0,
    G19_KEY_G2 = 1 << 1,
    G19_KEY_G3 = 1 << 2,
    G19_KEY_G4 = 1 << 3,
    G19_KEY_G5 = 1 << 4,
    G19_KEY_G6 = 1 << 5,
    G19_KEY_G7 = 1 << 6,
    G19_KEY_G8 = 1 << 7,
    G19_KEY_G9 = 1 << 8,
    G19_KEY_G10 = 1 << 9,
    G19_KEY_G11 = 1 << 10,
    G19_KEY_G12 = 1 << 11,

    G19_KEY_M1 = 1 << 12,
    G19_KEY_M2 = 1 << 13,
    G19_KEY_M3 = 1 << 14,
    G19_KEY_MR = 1 << 15,

    G19_KEY_LHOME = 1 << 16,
    G19_KEY_LCANCEL = 1 << 17,
    G19_KEY_LMENU = 1 << 18,
    G19_KEY_LOK = 1 << 19,
    G19_KEY_LRIGHT = 1 << 20,
    G19_KEY_LLEFT = 1 << 21,
    G19_KEY_LDOWN = 1 << 22,
    G19_KEY_LUP = 1 << 23,
    G19_KEY_LIGHT = 1 << 24
};

#endif // G19KEYS_HPP
