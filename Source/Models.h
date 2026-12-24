#pragma once

// Voicing tables: tweak these numbers to taste
struct Head {
    const char* name;
    int stages;                                   // gain stages
    float drive;                                  // max drive per stage
    float tight, preHz, preDb, fizz;              // input HPF, pre-EQ, stage LPF
    float bassHz, midHz, midBaseDb, trebleHz, presHz;
    unsigned int colour;
};

inline const Head heads[] = {
    { "Bogner Shiva",        3,  7.0f,  80, 650, 3,  9000, 110, 600,  1, 2800, 4200, 0xffb56cff },
    { "Marshall JCM800 2203",3,  9.0f, 150, 900, 6,  9500, 120, 750,  2, 3000, 4500, 0xffffc247 },
    { "Peavey 5150",         4, 11.0f, 130, 1200, 4, 7500, 100, 500, -4, 2500, 3800, 0xffff4d4d },
    { "Victory V30 The Countess", 4, 8.0f, 120, 800, 5, 8500, 115, 700, 0, 3200, 4800, 0xff3fd6b0 }
};

struct Cab {
    const char* name;
    float hp, resHz, resDb, midHz, midDb, presHz, presDb, lp;
};

inline const Cab cabs[] = {
    { "Celestion Greenback",                 90, 110, 3, 450, -1.0f, 2200, 4.0f, 4800 },
    { "Celestion Creamback H",               75,  95, 4, 600,  1.5f, 2500, 3.0f, 5200 },
    { "Mesa/Boogie Rectifier Oversized",     65,  90, 6, 450, -4.0f, 3500, 3.0f, 5500 },
    { "Marshall 1960 (Celestion G12T-75)",   80, 105, 4, 500, -5.0f, 3800, 4.5f, 5600 }
};
