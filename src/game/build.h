// Where one build of the game keeps what we use. Every routine is checked by its first bytes, so on a wrong build Economy stays off
#pragma once
#include <cstdint>
#include <cstring>

struct Routine { uint32_t rva; const char* bytes; };
struct Call { uint32_t site, target; };

struct GameBuild {
    const char* id;
    // fields of the site
    uint32_t machines, player, items, models;
    uint32_t model_size;
    uint32_t site_name, site_file, site_save;                     // texts
    bool plain_names;                                             // file and save are plain C strings, no std::string
    // fields of the figure on foot
    uint32_t heading, look_yaw, look_pitch;
    Routine load_model, alloc, release, ground, make, give, send_back, foot, free_sized;
    int pos_slot;                                                 // a machine's position, in its table of methods
    // loose pieces: the game's own rocks
    uint32_t rocks, physics, arms, carried, materials, density;   // arms: where the site points to what `carried` is in, 0 if it is the site itself
    Call frame; Routine frame_fn;                                 // runs once for each picture's list of what is drawn
    bool frame_gives;                                             // it takes a place for its result before the site
    Routine rock_make, rock_remove, rock_drop, body_at, vehicles, place_at;
    uint32_t store;                                               // the station's rows, 0x20 each, the item's name first (not in the site)
    uint32_t poses;                                               // 0x160 bytes per machine
    uint32_t mounted, holder;                                     // the machines that can be on another one, and in each of them: the one it is on
    Call store_draw; Routine store_draw_fn;
    uint32_t grid;                                                // the ground
    Routine cell, set_cell;                                       // one of its cells: 32 bytes, a base height, its layers' materials at +0xC, their thicknesses at +0x10
    uint32_t recovery; Routine recover;                           // what the game takes from the account for a machine sent back, and the routine that takes it
    uint32_t till, balance, sums;                                 // till: as `arms`. sums: four doubles, what jobs paid, what was sold, what recovery and deliveries took, all since the map opened
    uint32_t aside, own;                                          // in another's game: that the player's own money is kept aside, and the money. 0: this build does not
    Call account_read, account_write[2]; Routine account_read_fn, account_write_fn;      // from and to the player's owned.toml
    Call menu; uint32_t menu_rows, menu_saves, menu_pages[3];     // the start screen, how large one of its maps and saves is, and the marks that settings, mods or a question is open
    uint32_t imgui, imgui_alloc, imgui_free, imgui_user;
    uint32_t account_start; Routine keeps_start;                  // where the reader's caller keeps what was read, for the pause menu's list: on its stack
    uint32_t beds; Routine bed_owner, bed_lay;                    // every bed and bucket, 0x340 bytes each; the machine it is on, or none; lays a load in it, as when a save is read
    Call pace; Routine pace_fn, picture;                          // asked in every frame of a map, with the game's renderer; draws an item's picture as its store does
    uint32_t tasks, task_size, task_pays;                         // the map's own jobs, and in each what it pays
    uint32_t task_state, tasks_done; Routine task_done, task_pay; // task_state: as `arms`. When each was done, 20 bytes each; the routines that mark one and pay for it
    Call task_run[2]; Routine task_run_fn;                        // looks each tick whether one of them is done, and pays for it: when playing, and when catching up
    Call tracker; Routine tracker_fn;                             // draws them in the top right corner, and tells how far down it reaches. Asked only while they are to be seen
    uint32_t leaving, jobs_on, all_off; Routine leave;            // in the frame of the routine that plays a map, from where it calls `pace`: what `leave` wants, whether the player has the jobs shown, and whether nothing is shown
    Routine climb_out;                                            // the player gets out of the machine they sit in, as by the key for it
};

inline const GameBuild kBuilds[] = {
    { "8bc760ee0dcf",
      0x15760, 0x15C14, 0x16CB0, 0x11A58, 0xC0,
      0x5C78, 0x5D20, 0x5DA0, false,
      0x1190, 0x1210, 0x1214,
      { 0xF7D020, "4157415641554154555756534881ec68" },
      { 0x1CFAA80, "5756534883ec20488d42ff4889d34831" },
      { 0x1CFA980, "4883ec28ff15aea65c00904883c428c3" },
      { 0xD19D00, "c5e057db448b81202c0000c5fa10a124" },
      { 0x10B36F0, "415641554154555756534881ec100100" },
      { 0x109EEE0, "4157415641554154555756534881ecb8" },
      { 0x10BF3A0, "5756534883ec404989ca4189d34c89c3" },
      { 0xD4E440, "4157415641554154555756534881ec58" },
      { 0x1CFA990, "e9dbffffff9090909090909090909090" },
      30,
      0x11B30, 0x4A40, 0, 0x1130C, 0x31B8, 0x5C58,
      { 0xEACF04, 0xF0E630 }, { 0xF0E630, "5756534883ec30c5f9efc04889cec5fa" }, false,
      { 0xD8CD40, "4157415641554154555756534881ec78" },
      { 0x126E500, "5756534883ec20488d1cd24889d7488b" },
      { 0xE11BA0, "4154555756534881ecc00000008bb90c" },
      { 0x4B4180, "534883ec20488b4228488b5038448944" },
      { 0xD52640, "555756534883ec484c8b896857010048" },
      { 0xFA56B0, "4157415641554154555756534881ec68" },
      0x20952E0, 0x171B0, 0x11BE8, 0x1050,
      { 0x1375426, 0x136D410 }, { 0x136D410, "4157415641554154555756534881ecf8" },
      0x3978, { 0x8F9FB0, "5756534c8b89580800" }, { 0x914620, "4157415641554154555756534883ec48" },
      0x2CB8, { 0xD5AA00, "534883ec304989ca80b940070100000f" },
      0, 0x114D0, 0x114D8, 0, 0,
      { 0x96A478, 0xB704A0 }, { { 0x97A21A, 0xB6EA10 }, { 0x97B7F6, 0xB6EA10 } }, { 0xB704A0, "534883ec50488d4c2430e851f5ffff48" }, { 0xB6EA10, "56534883ec684889cac5f910d1488d4c" },
      { 0x93F0A7, 0x12E7070 }, 0xE8, 0x100, { 0x1C6, 0x1D0, 0x1CE }, 0x22BA728, 0x1D25678, 0x1D25670, 0x22BA7A0,
      0x920, { 0x96A499, "c5fb11842420090000" },
      0x16710, { 0x11D5460, "415641554154555756534881ecd00100" }, { 0x11DBD90, "4157415641554154555756534881ec08" },
      { 0x9739E9, 0x13C72B0 }, { 0x13C72B0, "4883ec38803d661fee000074130fb605" }, { 0x134D8F0, "5756534881ec100100004c898c244801" },
      0x5F38, 0x1E0, 0x1D4, 0, 0x2508, { 0x423AE0, "8b02483b41080f83940000004c8b5c24" }, { 0xE7CFB0, "4157415641554154555756534881ecf8" },
      { { 0xFCF1CD, 0xE97740 }, { 0x11B0B16, 0xE97740 } }, { 0xE97740, "4157415641554154555756534881ecc8" },
      { 0x97F31C, 0x130E040 }, { 0x130E040, "4157415641554154555756534881ec28" },
      0x1120, 0xAB3, 0xAAD, { 0x940480, "534883ec20488b01448b80bc74010048" },
      { 0xDB1EC0, "4157b8502100004156415455575653e83cdfc0004829c4c5f811b42410210000c5f811bc24202100" } },
    { "d92831bb5c11",
      0x11820, 0x11B14, 0x124A0, 0xE460, 0xD8,
      0x3F00, 0x3F90, 0x3FB0, true,
      0x1190, 0x1214, 0x1218,
      { 0xE431E0, "4157415641554154555756534883ec28" },
      { 0x1B24D70, "5756534883ec20488d42ff4889d34831" },
      { 0x1B24C70, "4883ec28ff15eeb35400904883c428c3" },
      { 0xC39920, "c5d857e4448b81f8100000c5fa109964" },
      { 0xF88C60, "41564154555756534881ec1801000048" },
      { 0xF71EF0, "4157415641554154555756534881ec88" },
      { 0xD65050, "4154555756534883ec504889ce89d34d" },
      { 0xC65D40, "4157415641554154555756534881ec68" },
      { 0x1B24C80, "e9dbffffff9090909090909090909090" },
      31,
      0xE538, 0x2C60, 0xDFB0, 0, 0x13E8, 0x3EE0,
      { 0xD90857, 0xDFAD00 }, { 0xDFAD00, "555756534883ec58c5f811742440c5c9" }, true,
      { 0xC7CA50, "4157415641554154555756534881ec88" },
      { 0x11469C0, "5756534883ec20488d1cd24889d7488b" },
      { 0xD00D50, "41554154555756534881ecc800000048" },
      { 0x4EBA30, "56534881eca8000000488b4228488b50" },
      { 0xC69A20, "555756534883ec584c8b892818010048" },
      { 0xE4B690, "4157415641554154555756534881ec88" },
      0x1E3F3E0, 0x126D8, 0xE5D8, 0x1060,
      { 0x1240AB6, 0x1236110 }, { 0x1236110, "4157415641554154555756534881ecd8060000" },
      0x1BB8, { 0x8B6410, "4883ec2889d04189d131d24989c8f7b1" }, { 0x8B6C00, "41574156555756534883ec580f117424" },
      0x1198, { 0xCF8A90, "534883ec404989ca80b9e8d80000000f" },
      0xE018, 0x68, 0xB0, 0x70, 0xA8,
      { 0x919B44, 0xAB5350 }, { { 0x92BFDD, 0xAB5680 }, { 0x92C6DE, 0xAB5680 } }, { 0xAB5350, "4156555756534883ec70488d6c2440c6" }, { 0xAB5680, "56534883ec684889cac5f910d1488d4c" },
      { 0x8F9F99, 0x11B14F0 }, 0xE8, 0x100, { 0x1C6, 0x1D0, 0x1CE }, 0x2065CC8, 0x1B56C98, 0x1B56C90, 0x2065D40,
      0xB10, { 0x919B71, "c5fb118424100b0000" },
      0x12390, { 0x10CB230, "415641554154555756534881ecd00100" }, { 0x10CD560, "4157415641554154555756534881ec08010000" },
      { 0x922DB7, 0x129ED50 }, { 0x129ED50, "4883ec38803d665adb000074130fb605" }, { 0x121BB00, "555756534881ec180100004c898c2458" },
      0x40E8, 0x168, 0x15C, 0xAE8, 0x128, { 0x45BFB0, "8b02483b41080f83940000004c8b5c24" }, { 0xCF7230, "4157415641554154555756534881ecf8000000" },
      { { 0xE81D89, 0xE9F8A0 }, { 0x109DF8D, 0xE9F8A0 } }, { 0xE9F8A0, "4157415641554154555756534881ec28040000" },
      { 0x92D3BF, 0x11D8F30 }, { 0x11D8F30, "4157415641554154555756534881ec08030000" },
      0x14C0, 0xE28, 0xE22, { 0x8FE690, "534883ec20488b01448b80e429010048" },
      { 0xCA5F00, "4157b8502200004156415455575653e8fceabe004829c4c5f811b42410220000c5f811bc24202200" } },
};

inline const GameBuild* FindBuild(const char* id) {
    for (const GameBuild& b : kBuilds) if (id && !strcmp(id, b.id)) return &b;
    return nullptr;
}
inline bool Matches(const uint8_t* game, const Routine& r) {
    auto hex = [](char c) { return c <= '9' ? c - '0' : c - 'a' + 10; };
    for (int i = 0; r.bytes[i * 2]; i++) if (game[r.rva + i] != hex(r.bytes[i * 2]) * 16 + hex(r.bytes[i * 2 + 1])) return false;
    return true;
}
template <class T> T& At(uintptr_t p) { return *reinterpret_cast<T*>(p); }
