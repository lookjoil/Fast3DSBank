#include <3ds.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <string>
#include <vector>
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <sys/stat.h>
#include <dirent.h>

static const char* N3DS_DIR = "sdmc:/Nintendo 3DS";
static const char* BANK_ROOT = "sdmc:/3DSBank";
static const char* INI_PATH = "sdmc:/3DSBank/3DSBank.ini";
static const char* TITLE_CACHE_PATH = "sdmc:/3DSBank/titles.txt";
static const char* ICON_PACK_PATH = "sdmc:/3DSBank/icons.dat";

extern const u8 default_font_bin[];

static const int SCREEN_W = 400;
static const int SCREEN_H = 240;

struct Color { u8 r, g, b; };

static const Color COL_BG      = { 18,  22,  30 };
static const Color COL_WHITE   = { 240, 240, 240 };
static const Color COL_CYAN    = { 80, 220, 255 };
static const Color COL_GREEN   = { 80, 240, 120 };
static const Color COL_YELLOW  = { 255, 220,  60 };
static const Color COL_GRAY    = { 140, 150, 165 };
static const Color COL_RED     = { 255,  90,  90 };
static const Color COL_SEL_BG  = { 40,  55,  80 };
static const Color COL_WARN_BG = { 90,  25,  25 };

enum SortMode {
    SORT_RECENT = 0,
    SORT_NAME = 1,
    SORT_TID = 2,
    SORT_INSTALL = 3
};

enum UiLang {
    LANG_EN = 0,
    LANG_ZH = 1
};

static UiLang g_lang = LANG_ZH;
static bool g_hasSysFont = false;
//2
struct UiStrings {
    const char* activeTag;
    const char* readyTag;
    const char* newTag;
    const char* searchHint;
    const char* mainHelpAct;
    const char* mainHelpInact;
    const char* loadSlotFmt;
    const char* searchAllMsg;
    const char* addedSlotFmt;
    const char* noMatchGames;
    const char* noSlotGames;
    const char* allGamesTitle;
    const char* findPrefix;
    const char* sortNames[4];
    const char* sortMsgs[4];
    const char* namePrefix;
    const char* delBaseHelp;
    const char* delCanceled;
    const char* deletingMsg;
    const char* launchingMsg;
    const char* locatedFmt;
    const char* switchOkFmt;
    const char* rebootMsg;
    const char* fetchIconMsg;
    const char* swkbdHint;
    const char* swkbdCancel;
    const char* swkbdSearch;
    const char* cachingFmt;
    const char* runHelp;
    const char* locateHelp;
    const char* actListHelp;
    const char* inactListHelp;
};

static const UiStrings STR_EN = {
    "[ACTIVE]", "[READY]", "[NEW]",
    "[SELECT]Search All Games",
    "[X]Games [Y]New [L]Lang [R]Icon [START]Exit",
    "[A]Switch [X]Games [Y]New [L]Lang [START]Exit",
    "Loading %s, please wait...",
    "Searching all slots, please wait...",
    "Added %s (Press A to switch)",
    "No matching games found.",
    "No games in this slot.",
    "All Games", "Find: ",
    { "Recent", "Name", "ID", "Install" },
    { "Sorted by Recent Play.", "Sorted by Name.",
      "Sorted by Title ID.", "Sorted by Install Time." },
    "Name:",
    "[X]All [Y]TitleTicket [A]Title",
    "Canceled.", "Deleting, please wait...",
    "Launching...",
    "Located in %s (Press A to switch)",
    "Switched to %s!", "Rebooting 3DS...",
    "Fetching Anemone theme icon...",
    "Keyword (or empty for ALL)", "Cancel", "Search",
    "Caching %s (%d/%d)...",
    "[A]Run [SELECT]Search [B]Back",
    "[A]Locate Slot [SELECT]Search [B]Back",
    "[A]Run [X]Del [L]Sort [</>]Pg [B]Back",
    "[Up/Down]Select [</>]Page [B]Back"
};

static const UiStrings STR_ZH = {
    "[当前]", "[就绪]", "[新建]",
    "[SELECT]搜索全部游戏",
    "[X]游戏 [Y]新建 [L]英/中 [R]图标 [START]退出",
    "[A]切换 [X]游戏 [Y]新建 [L]英/中 [START]退出",
    "正在加载 %s，请稍候...",
    "正在搜索所有槽位，请稍候...",
    "已添加 %s (按 A 切换)",
    "未找到匹配的游戏。",
    "当前槽位暂无游戏。",
    "全部游戏", "搜索: ",
    { "最近", "名称", "编号", "安装" },
    { "已按最近游玩排序", "已按名称排序",
      "已按编号排序", "已按安装时间排序" },
    "名称:",
    "[X]全部 [Y]游戏+票据 [A]仅游戏",
    "已取消。", "正在删除，请稍候...",
    "正在启动...",
    "位于 %s (按 A 切换槽位)",
    "已切换至 %s！", "正在重启 3DS...",
    "正在获取 Anemone 主题图标...",
    "输入关键词(留空搜全部)", "取消", "搜索",
    "正在缓存 %s (%d/%d)...",
    "[A]启动 [SELECT]搜索 [B]返回",
    "[A]定位槽位 [SELECT]搜索 [B]返回",
    "[A]启动 [X]删除 [L]排序 [</>]翻页 [B]返回",
    "[上下]选择 [左右]翻页 [B]返回"
};

inline const UiStrings& tr() {
    return (g_lang == LANG_ZH) ? STR_ZH : STR_EN;
}

struct SlotItem {
    std::string folderName;
    bool exists;
    bool hasIcon;
    u16 iconPixels[24 * 24];
};

struct GameItem {
    std::string slotName;
    std::string fullTitleId;
    std::string lowTitleId;
    u64 titleId;
    int recentIndex;
    int installIndex;
    std::string displayName;
    bool hasUpdate;
    bool hasDlc;
    bool hasLuma;
    bool lumaChecked;
    bool hasIcon;
    u16 smallIcon[24 * 24];
};

//3
void clearScreen(u8* fb, Color c) {
    if (!fb) return;
    for (int i = 0; i < SCREEN_W * SCREEN_H; ++i) {
        fb[i * 3 + 0] = c.b;
        fb[i * 3 + 1] = c.g;
        fb[i * 3 + 2] = c.r;
    }
}

void drawRect(u8* fb, int x, int y, int w, int h, Color c) {
    if (!fb) return;
    for (int dy = 0; dy < h; ++dy) {
        int py = y + dy;
        if (py < 0 || py >= SCREEN_H) continue;
        for (int dx = 0; dx < w; ++dx) {
            int px = x + dx;
            if (px < 0 || px >= SCREEN_W) continue;
            int idx = (px * SCREEN_H + (SCREEN_H - 1 - py)) * 3;
            fb[idx + 0] = c.b;
            fb[idx + 1] = c.g;
            fb[idx + 2] = c.r;
        }
    }
}

inline void blendPixel(u8* fb, int px, int py, Color c, u8 a) {
    if (!fb || a == 0) return;
    if (px < 0 || px >= SCREEN_W || py < 0 || py >= SCREEN_H) return;
    int idx = (px * SCREEN_H + (SCREEN_H - 1 - py)) * 3;
    if (a == 255) {
        fb[idx + 0] = c.b;
        fb[idx + 1] = c.g;
        fb[idx + 2] = c.r;
    } else {
        u32 inv = 255 - a;
        fb[idx + 0] = (u8)((c.b * a + fb[idx + 0] * inv) / 255);
        fb[idx + 1] = (u8)((c.g * a + fb[idx + 1] * inv) / 255);
        fb[idx + 2] = (u8)((c.r * a + fb[idx + 2] * inv) / 255);
    }
}

void drawSysGlyph(u8* fb, int dstX, int dstY,
                  const fontGlyphPos_s& gpos, Color c, float sc) {
    const u8* sheet =
        (const u8*)fontGetGlyphSheetTex(NULL, gpos.sheetIndex);
    if (!sheet) return;

    TGLP_s* tglp = fontGetGlyphInfo(NULL);
    int sheetW = tglp->sheetWidth;
    int sheetH = tglp->sheetHeight;
    if (sheetW <= 0 || sheetH <= 0) return;

    int srcX0 = (int)(gpos.texcoord.left * sheetW + 0.5f);
    int srcX1 = (int)(gpos.texcoord.right * sheetW + 0.5f);
    int srcY0 = (int)((1.0f - gpos.texcoord.top) * sheetH + 0.5f);
    int srcY1 = (int)((1.0f - gpos.texcoord.bottom) * sheetH + 0.5f);

    if (srcX0 > srcX1) std::swap(srcX0, srcX1);
    if (srcY0 > srcY1) std::swap(srcY0, srcY1);

    int gw = srcX1 - srcX0;
    int gh = srcY1 - srcY0;
    if (gw <= 0 || gh <= 0) return;

    int drawW = std::max(1, (int)(gw * sc + 0.5f));
    int drawH = std::max(1, (int)(gh * sc + 0.5f));

    static const u8 tileOrder[64] = {
         0,  1,  4,  5, 16, 17, 20, 21,
         2,  3,  6,  7, 18, 19, 22, 23,
         8,  9, 12, 13, 24, 25, 28, 29,
        10, 11, 14, 15, 26, 27, 30, 31,
        32, 33, 36, 37, 48, 49, 52, 53,
        34, 35, 38, 39, 50, 51, 54, 55,
        40, 41, 44, 45, 56, 57, 60, 61,
        42, 43, 46, 47, 58, 59, 62, 63
    };

    int tilesPerRow = sheetW / 8;
    for (int dy = 0; dy < drawH; ++dy) {
        int sy = srcY0 + (dy * gh) / drawH;
        if (sy < 0 || sy >= sheetH) continue;
        int ty = sy / 8, py = sy % 8;

        for (int dx = 0; dx < drawW; ++dx) {
            int sx = srcX0 + (dx * gw) / drawW;
            if (sx < 0 || sx >= sheetW) continue;
            int tx = sx / 8, px = sx % 8;

            int tileIdx = ty * tilesPerRow + tx;
            int inTile = tileOrder[py * 8 + px];
            u8 bVal = sheet[tileIdx * 32 + (inTile >> 1)];
            u8 a4 = (inTile & 1) ? (bVal >> 4) : (bVal & 0x0F);
            if (a4 > 0) {
                blendPixel(fb, dstX + dx, dstY + dy, c, a4 * 17);
            }
        }
    }
}

void drawAsciiFallbackChar(u8* fb, int x, int y, char ch, Color c) {
    unsigned char uch = (unsigned char)ch;
    if (uch < 32 || uch > 126) uch = '?';
    const u8* glyph = default_font_bin + uch * 8;
    for (int row = 0; row < 8; ++row) {
        u8 bits = glyph[row];
        int dy0 = (row * 3) / 2;
        int dy1 = ((row + 1) * 3) / 2;
        for (int col = 0; col < 8; ++col) {
            if (bits & (1 << (7 - col))) {
                int dx0 = (col * 3) / 2;
                int dx1 = ((col + 1) * 3) / 2;
                drawRect(fb, x + dx0, y + dy0,
                         dx1 - dx0, dy1 - dy0, c);
            }
        }
    }
}

void drawMedText(u8* fb, int x, int y, const std::string& text,
                 Color c, int maxX = SCREEN_W - 10) {
    if (!g_hasSysFont) {
        int curX = x;
        for (char ch : text) {
            if (curX + 12 > maxX) break;
            drawAsciiFallbackChar(fb, curX, y, ch, c);
            curX += 12;
        }
        return;
    }

    const float scale = 0.76f;
    TGLP_s* tglp = fontGetGlyphInfo(NULL);
    int baseOff = (int)(tglp->baselinePos * scale);
    const uint8_t* p = (const uint8_t*)text.c_str();
    float curX = (float)x;

    while (*p) {
        uint32_t cp = 0;
        ssize_t units = decode_utf8(&cp, p);
        if (units <= 0) { p++; continue; }
        p += units;
        if (cp == '\r' || cp == '\n') continue;

        int gIdx = fontGlyphIndexFromCodePoint(NULL, cp);
        fontGlyphPos_s gpos;
        fontCalcGlyphPos(&gpos, NULL, gIdx,
                         GLYPH_POS_CALC_VTXCOORD, scale, scale);

        float adv = gpos.xAdvance;
        if (adv <= 0.1f) adv = 12.0f * scale;
        if (curX + adv > maxX) break;

        int dx = (int)(curX + gpos.vtxcoord.left + 0.5f);
        int dy = y + baseOff + (int)(gpos.vtxcoord.top + 0.5f) - 17;
        drawSysGlyph(fb, dx, dy, gpos, c, scale);
        curX += adv;
    }
}

//4
void drawSmallIcon(u8* fb, int dstX, int dstY,
                   const u16* iconData, bool hasIcon) {
    const int sz = 24;
    if (!hasIcon || !iconData) {
        drawRect(fb, dstX, dstY, sz, sz, { 55, 65, 85 });
        drawRect(fb, dstX + 2, dstY + 2, sz - 4, sz - 4, { 35, 42, 56 });
        return;
    }

    static const u8 tileOrder[64] = {
         0,  1,  4,  5, 16, 17, 20, 21,
         2,  3,  6,  7, 18, 19, 22, 23,
         8,  9, 12, 13, 24, 25, 28, 29,
        10, 11, 14, 15, 26, 27, 30, 31,
        32, 33, 36, 37, 48, 49, 52, 53,
        34, 35, 38, 39, 50, 51, 54, 55,
        40, 41, 44, 45, 56, 57, 60, 61,
        42, 43, 46, 47, 58, 59, 62, 63
    };

    for (int sy = 0; sy < sz; ++sy) {
        int py = dstY + sy;
        if (py < 0 || py >= SCREEN_H) continue;
        int ty = sy / 8, inY = sy % 8;

        for (int sx = 0; sx < sz; ++sx) {
            int px = dstX + sx;
            if (px < 0 || px >= SCREEN_W) continue;
            int tx = sx / 8, inX = sx % 8;

            int tileIdx = ty * 3 + tx;
            int inTile = tileOrder[inY * 8 + inX];
            u16 c565 = iconData[tileIdx * 64 + inTile];

            u8 r = (u8)(((c565 >> 11) & 0x1F) * 255 / 31);
            u8 g = (u8)(((c565 >> 5)  & 0x3F) * 255 / 63);
            u8 b = (u8)(( c565        & 0x1F) * 255 / 31);

            int idx = (px * SCREEN_H + (SCREEN_H - 1 - py)) * 3;
            fb[idx + 0] = b;
            fb[idx + 1] = g;
            fb[idx + 2] = r;
        }
    }
}

struct BitReader {
    const u8* data;
    size_t size;
    size_t bytePos;
    int bitPos;

    u32 readBits(int n) {
        u32 val = 0;
        for (int i = 0; i < n; ++i) {
            if (bytePos >= size) return 0;
            u32 bit = (data[bytePos] >> bitPos) & 1U;
            val |= (bit << i);
            if (++bitPos == 8) {
                bitPos = 0;
                bytePos++;
            }
        }
        return val;
    }

    void alignByte() {
        if (bitPos != 0) {
            bitPos = 0;
            bytePos++;
        }
    }
};

struct HuffTree {
    int counts[16];
    int symbols[288];

    bool build(const u8* lengths, int numSym) {
        memset(counts, 0, sizeof(counts));
        for (int i = 0; i < numSym; ++i) {
            if (lengths[i] > 15) return false;
            counts[lengths[i]]++;
        }
        counts[0] = 0;
        int offsets[16];
        offsets[1] = 0;
        for (int i = 1; i < 15; ++i) {
            offsets[i + 1] = offsets[i] + counts[i];
        }
        for (int i = 0; i < numSym; ++i) {
            if (lengths[i] != 0) {
                symbols[offsets[lengths[i]]++] = i;
            }
        }
        return true;
    }

    int decode(BitReader& br) const {
        int code = 0, first = 0, index = 0;
        for (int len = 1; len <= 15; ++len) {
            code |= (int)br.readBits(1);
            int count = counts[len];
            if (code - count < first) {
                return symbols[index + (code - first)];
            }
            index += count;
            first = (first + count) << 1;
            code <<= 1;
        }
        return -1;
    }
};

bool zlibDecompressSimple(const u8* src, size_t srcLen,
                          std::vector<u8>& out, size_t expSz) {
    if (srcLen < 6) return false;
    BitReader br{ src + 2, srcLen - 2, 0, 0 };
    out.clear();
    out.reserve(expSz);

    static const int lenBase[29] = {
        3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,
        31,35,43,51,59,67,83,99,115,131,163,195,227,258
    };
    static const int lenExt[29] = {
        0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,
        2,3,3,3,3,4,4,4,4,5,5,5,5,0
    };
    static const int distBase[30] = {
        1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,
        513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577
    };
    static const int distExt[30] = {
        0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,
        6,7,7,8,8,9,9,10,10,11,11,12,12,13,13
    };
    static const int clOrder[19] = {
        16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15
    };

    bool bfinal = false;
    while (!bfinal) {
        bfinal = (br.readBits(1) != 0);
        u32 btype = br.readBits(2);

        if (btype == 0) {
            br.alignByte();
            if (br.bytePos + 4 > br.size) return false;
            u16 len  = (u16)(br.data[br.bytePos] |
                             (br.data[br.bytePos + 1] << 8));
            u16 nlen = (u16)(br.data[br.bytePos + 2] |
                             (br.data[br.bytePos + 3] << 8));
            br.bytePos += 4;
            if ((u16)~len != nlen || br.bytePos + len > br.size)
                return false;
            out.insert(out.end(), br.data + br.bytePos,
                       br.data + br.bytePos + len);
            br.bytePos += len;
        } else if (btype == 1 || btype == 2) {
            HuffTree litTree, distTree;
            if (btype == 1) {
                u8 litLens[288], distLens[32];
                for (int i = 0; i <= 143; ++i) litLens[i] = 8;
                for (int i = 144; i <= 255; ++i) litLens[i] = 9;
                for (int i = 256; i <= 279; ++i) litLens[i] = 7;
                for (int i = 280; i <= 287; ++i) litLens[i] = 8;
                for (int i = 0; i < 32; ++i) distLens[i] = 5;
                litTree.build(litLens, 288);
                distTree.build(distLens, 32);
            } else {
                int hlit  = (int)br.readBits(5) + 257;
                int hdist = (int)br.readBits(5) + 1;
                int hclen = (int)br.readBits(4) + 4;
                u8 clLens[19] = {0};
                for (int i = 0; i < hclen; ++i)
                    clLens[clOrder[i]] = (u8)br.readBits(3);

                HuffTree clTree;
                if (!clTree.build(clLens, 19)) return false;

                int totalCodes = hlit + hdist;
                std::vector<u8> codeLens(totalCodes, 0);
                int idx = 0;
                while (idx < totalCodes) {
                    int sym = clTree.decode(br);
                    if (sym < 0) return false;
                    if (sym < 16) {
                        codeLens[idx++] = (u8)sym;
                    } else if (sym == 16) {
                        if (idx == 0) return false;
                        int rep = (int)br.readBits(2) + 3;
                        u8 prev = codeLens[idx - 1];
                        while (rep-- > 0 && idx < totalCodes)
                            codeLens[idx++] = prev;
                    } else if (sym == 17) {
                        int rep = (int)br.readBits(3) + 3;
                        while (rep-- > 0 && idx < totalCodes)
                            codeLens[idx++] = 0;
                    } else if (sym == 18) {
                        int rep = (int)br.readBits(7) + 11;
                        while (rep-- > 0 && idx < totalCodes)
                            codeLens[idx++] = 0;
                    }
                }
                if (!litTree.build(codeLens.data(), hlit)) return false;
                if (!distTree.build(codeLens.data() + hlit, hdist))
                    return false;
            }

            while (true) {
                int sym = litTree.decode(br);
                if (sym < 0) return false;
                if (sym < 256) {
                    out.push_back((u8)sym);
                } else if (sym == 256) {
                    break;
                } else {
                    int lIdx = sym - 257;
                    if (lIdx < 0 || lIdx >= 29) return false;
                    int length = lenBase[lIdx] +
                                 (int)br.readBits(lenExt[lIdx]);
                    int dIdx = distTree.decode(br);
                    if (dIdx < 0 || dIdx >= 30) return false;
                    int dist = distBase[dIdx] +
                               (int)br.readBits(distExt[dIdx]);
                    if (dist <= 0 || (size_t)dist > out.size())
                        return false;
                    for (int k = 0; k < length; ++k) {
                        out.push_back(out[out.size() - (size_t)dist]);
                    }
                }
            }
        } else {
            return false;
        }
    }
    return out.size() == expSz;
}
//5
static u32 readBe32(const u8* p) {
    return ((u32)p[0] << 24) | ((u32)p[1] << 16) |
           ((u32)p[2] << 8)  | (u32)p[3];
}

static u8 paethPredictor(int a, int b, int c) {
    int p = a + b - c;
    int pa = std::abs(p - a);
    int pb = std::abs(p - b);
    int pc = std::abs(p - c);
    if (pa <= pb && pa <= pc) return (u8)a;
    if (pb <= pc) return (u8)b;
    return (u8)c;
}

bool loadPngTo24x24Rgb565(const std::string& pngPath,
                           u16* outRgb565) {
    FILE* f = fopen(pngPath.c_str(), "rb");
    if (!f) return false;

    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (fsize < 33 || fsize > 2 * 1024 * 1024) {
        fclose(f);
        return false;
    }

    std::vector<u8> fileBuf((size_t)fsize);
    if (fread(fileBuf.data(), 1, (size_t)fsize, f) != (size_t)fsize) {
        fclose(f);
        return false;
    }
    fclose(f);

    static const u8 pngSig[8] = {
        137, 80, 78, 71, 13, 10, 26, 10
    };
    if (memcmp(fileBuf.data(), pngSig, 8) != 0) return false;

    u32 imgW = 0, imgH = 0;
    u8 bitDepth = 0, colorType = 0, interlace = 0;
    std::vector<u8> palette, trns, idatData;

    size_t pos = 8;
    while (pos + 12 <= fileBuf.size()) {
        u32 chunkLen = readBe32(fileBuf.data() + pos);
        const u8* cType = fileBuf.data() + pos + 4;
        if (pos + 12 + (size_t)chunkLen > fileBuf.size()) break;
        const u8* cData = fileBuf.data() + pos + 8;

        if (memcmp(cType, "IHDR", 4) == 0 && chunkLen >= 13) {
            imgW = readBe32(cData);
            imgH = readBe32(cData + 4);
            bitDepth = cData[8];
            colorType = cData[9];
            interlace = cData[12];
        } else if (memcmp(cType, "PLTE", 4) == 0) {
            palette.assign(cData, cData + chunkLen);
        } else if (memcmp(cType, "tRNS", 4) == 0) {
            trns.assign(cData, cData + chunkLen);
        } else if (memcmp(cType, "IDAT", 4) == 0) {
            idatData.insert(idatData.end(), cData, cData + chunkLen);
        } else if (memcmp(cType, "IEND", 4) == 0) {
            break;
        }
        pos += 12 + (size_t)chunkLen;
    }

    if (imgW == 0 || imgH == 0 || imgW > 1024 || imgH > 1024 ||
        bitDepth != 8 || interlace != 0 || idatData.empty()) {
        return false;
    }

    int channels = 0;
    if (colorType == 0) channels = 1;
    else if (colorType == 2) channels = 3;
    else if (colorType == 3) channels = 1;
    else if (colorType == 4) channels = 2;
    else if (colorType == 6) channels = 4;
    else return false;

    size_t stride = (size_t)imgW * channels;
    size_t rawSize = (size_t)imgH * (stride + 1);
    std::vector<u8> rawBuf;

    if (!zlibDecompressSimple(idatData.data(), idatData.size(),
                              rawBuf, rawSize)) {
        return false;
    }

    std::vector<u8> recon((size_t)imgH * stride);
    for (u32 y = 0; y < imgH; ++y) {
        u8 fType = rawBuf[y * (stride + 1)];
        const u8* srcRow = rawBuf.data() + y * (stride + 1) + 1;
        u8* dstRow = recon.data() + y * stride;
        const u8* prevRow =
            (y > 0) ? (recon.data() + (y - 1) * stride) : nullptr;

        for (size_t x = 0; x < stride; ++x) {
            u8 a = (x >= (size_t)channels) ? dstRow[x - channels] : 0;
            u8 b = prevRow ? prevRow[x] : 0;
            u8 c = (prevRow && x >= (size_t)channels)
                   ? prevRow[x - channels] : 0;

            if (fType == 0) dstRow[x] = srcRow[x];
            else if (fType == 1) dstRow[x] = (u8)(srcRow[x] + a);
            else if (fType == 2) dstRow[x] = (u8)(srcRow[x] + b);
            else if (fType == 3)
                dstRow[x] = (u8)(srcRow[x] + ((a + b) >> 1));
            else if (fType == 4)
                dstRow[x] = (u8)(srcRow[x] + paethPredictor(a, b, c));
            else return false;
        }
    }

    for (int dy = 0; dy < 24; ++dy) {
        u32 sy = (u32)((dy * imgH) / 24);
        if (sy >= imgH) sy = imgH - 1;
        for (int dx = 0; dx < 24; ++dx) {
            u32 sx = (u32)((dx * imgW) / 24);
            if (sx >= imgW) sx = imgW - 1;

            const u8* px = recon.data() + sy * stride + sx * channels;
            u8 r = 0, g = 0, b = 0, a = 255;

            if (colorType == 0) {
                r = g = b = px[0];
            } else if (colorType == 2) {
                r = px[0]; g = px[1]; b = px[2];
            } else if (colorType == 3) {
                size_t idx = px[0];
                if (idx * 3 + 2 < palette.size()) {
                    r = palette[idx * 3 + 0];
                    g = palette[idx * 3 + 1];
                    b = palette[idx * 3 + 2];
                }
                if (idx < trns.size()) a = trns[idx];
            } else if (colorType == 4) {
                r = g = b = px[0]; a = px[1];
            } else if (colorType == 6) {
                r = px[0]; g = px[1]; b = px[2]; a = px[3];
            }

            if (a < 255) {
                r = (u8)((r * a + COL_BG.r * (255 - a)) / 255);
                g = (u8)((g * a + COL_BG.g * (255 - a)) / 255);
                b = (u8)((b * a + COL_BG.b * (255 - a)) / 255);
            }

            u16 c565 = (u16)(((r >> 3) << 11) |
                             ((g >> 2) << 5)  | (b >> 3));
            outRgb565[dy * 24 + dx] = c565;
        }
    }
    return true;
}

void drawLinearIcon24(u8* fb, int dstX, int dstY,
                      const u16* iconData, bool hasIcon) {
    const int sz = 24;
    if (!hasIcon || !iconData) {
        drawRect(fb, dstX, dstY, sz, sz, { 55, 65, 85 });
        drawRect(fb, dstX + 2, dstY + 2, sz - 4, sz - 4, { 35, 42, 56 });
        return;
    }

    for (int sy = 0; sy < sz; ++sy) {
        int py = dstY + sy;
        if (py < 0 || py >= SCREEN_H) continue;
        for (int sx = 0; sx < sz; ++sx) {
            int px = dstX + sx;
            if (px < 0 || px >= SCREEN_W) continue;
            u16 c565 = iconData[sy * sz + sx];
            u8 r = (u8)(((c565 >> 11) & 0x1F) * 255 / 31);
            u8 g = (u8)(((c565 >> 5)  & 0x3F) * 255 / 63);
            u8 b = (u8)(( c565        & 0x1F) * 255 / 31);

            int idx = (px * SCREEN_H + (SCREEN_H - 1 - py)) * 3;
            fb[idx + 0] = b;
            fb[idx + 1] = g;
            fb[idx + 2] = r;
        }
    }
}

//6
#pragma pack(push, 1)
struct IconCacheRecord {
    char titleId[16];
    u16 pixels[24 * 24];
};
#pragma pack(pop)

bool dirExists(const char* path) {
    struct stat st;
    return (stat(path, &st) == 0 && S_ISDIR(st.st_mode));
}

void ensureDir(const char* path) {
    if (!dirExists(path)) mkdir(path, 0777);
}

void ensureDirRecursive(const std::string& path) {
    if (path.empty()) return;
    std::string cur;
    for (size_t i = 0; i < path.size(); ++i) {
        cur.push_back(path[i]);
        if (path[i] == '/' && cur.size() > 6) {
            ensureDir(cur.c_str());
        }
    }
    ensureDir(path.c_str());
}

std::string trim(const std::string& s) {
    size_t st = s.find_first_not_of(" \t\r\n");
    if (st == std::string::npos) return "";
    size_t ed = s.find_last_not_of(" \t\r\n");
    return s.substr(st, ed - st + 1);
}

std::string toUpperStr(std::string s) {
    for (char& c : s) c = (char)toupper((unsigned char)c);
    return s;
}

std::string toLowerStr(std::string s) {
    for (char& c : s) c = (char)tolower((unsigned char)c);
    return s;
}

bool containsIgnoreCase(const std::string& hay,
                        const std::string& ndl) {
    if (ndl.empty()) return true;
    return toUpperStr(hay).find(toUpperStr(ndl)) != std::string::npos;
}

bool isHex32Name(const std::string& name) {
    if (name.size() != 32) return false;
    for (char c : name) {
        if (!isxdigit((unsigned char)c)) return false;
    }
    return true;
}

std::string decodeUtf16LeToUtf8(const u8* raw, size_t maxChars) {
    std::string out;
    out.reserve(maxChars * 3);

    for (size_t i = 0; i < maxChars; ++i) {
        u16 ch = (u16)(raw[i * 2] | (raw[i * 2 + 1] << 8));
        if (ch == 0x0000) break;
        if (ch == '\n' || ch == '\r' || ch == '\t') {
            out.push_back(' ');
            continue;
        }

        u32 cp = ch;
        if (ch >= 0xD800 && ch <= 0xDBFF && (i + 1) < maxChars) {
            u16 lo = (u16)(raw[(i + 1) * 2] |
                           (raw[(i + 1) * 2 + 1] << 8));
            if (lo >= 0xDC00 && lo <= 0xDFFF) {
                cp = 0x10000 + (((u32)(ch - 0xD800) << 10) |
                                (u32)(lo - 0xDC00));
                i++;
            } else {
                continue;
            }
        } else if (ch >= 0xDC00 && ch <= 0xDFFF) {
            continue;
        }

        if (cp < 0x80) {
            out.push_back((char)cp);
        } else if (cp < 0x800) {
            out.push_back((char)(0xC0 | (cp >> 6)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back((char)(0xE0 | (cp >> 12)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else {
            out.push_back((char)(0xF0 | (cp >> 18)));
            out.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        }
    }

    size_t first = out.find_first_not_of(' ');
    if (first == std::string::npos) return "";
    size_t last = out.find_last_not_of(' ');
    return out.substr(first, last - first + 1);
}

std::unordered_map<std::string, std::string> loadTitleCacheMap() {
    std::unordered_map<std::string, std::string> map;
    const char* paths[2] = {
        "sdmc:/3ds/titles.txt", TITLE_CACHE_PATH
    };
    for (const char* p : paths) {
        FILE* f = fopen(p, "r");
        if (!f) continue;
        char line[256];
        while (fgets(line, sizeof(line), f)) {
            std::string s(line);
            size_t eq = s.find('=');
            if (eq == std::string::npos) continue;
            std::string k = toUpperStr(trim(s.substr(0, eq)));
            std::string v = trim(s.substr(eq + 1));
            if (k.size() == 16 && !v.empty() && !map.count(k)) {
                map[k] = v;
            }
        }
        fclose(f);
    }
    return map;
}

std::unordered_map<std::string, std::vector<u16>>
loadAllCachedIcons() {
    std::unordered_map<std::string, std::vector<u16>> iconMap;
    FILE* f = fopen(ICON_PACK_PATH, "rb");
    if (!f) return iconMap;
    IconCacheRecord rec;
    while (fread(&rec, sizeof(IconCacheRecord), 1, f) == 1) {
        std::string id(rec.titleId, 16);
        iconMap[id] = std::vector<u16>(rec.pixels,
                                       rec.pixels + 24 * 24);
    }
    fclose(f);
    return iconMap;
}

void appendTitleCache(const std::string& fullTid,
                      const std::string& titleName) {
    if (titleName.empty() || titleName == fullTid) return;
    ensureDir(BANK_ROOT);
    FILE* f = fopen(TITLE_CACHE_PATH, "a");
    if (!f) return;
    fprintf(f, "%s=%s\n", fullTid.c_str(), titleName.c_str());
    fclose(f);
}

void appendIconCache(const std::string& fullTid,
                     const u16* iconData) {
    if (fullTid.size() != 16 || !iconData) return;
    ensureDir(BANK_ROOT);
    FILE* f = fopen(ICON_PACK_PATH, "ab");
    if (!f) return;
    IconCacheRecord rec;
    memcpy(rec.titleId, fullTid.c_str(), 16);
    memcpy(rec.pixels, iconData, 24 * 24 * sizeof(u16));
    fwrite(&rec, sizeof(IconCacheRecord), 1, f);
    fclose(f);
}


//7
bool loadGameSMDHInfo(u64 titleId, u16* outIcon,
                      std::string& outName) {
    u32 archParams[4] = {
        (u32)(titleId & 0xFFFFFFFF),
        (u32)(titleId >> 32),
        MEDIATYPE_SD, 0
    };
    u32 iconLowPath[5] = { 0, 0, 2, 0x6E6F6369, 0 };
    FS_Path aPath = { PATH_BINARY, sizeof(archParams), archParams };
    FS_Path fPath = { PATH_BINARY, sizeof(iconLowPath), iconLowPath };

    Handle fh = 0;
    Result res = FSUSER_OpenFileDirectly(
        &fh, ARCHIVE_SAVEDATA_AND_CONTENT,
        aPath, fPath, FS_OPEN_READ, 0);
    if (R_FAILED(res)) return false;

    static u8 smdhBuf[0x36C0];
    u32 bytesRead = 0;
    res = FSFILE_Read(fh, &bytesRead, 0, smdhBuf, 0x36C0);
    FSFILE_Close(fh);

    if (R_FAILED(res) || bytesRead != 0x36C0 ||
        memcmp(smdhBuf, "SMDH", 4) != 0) {
        return false;
    }

    memcpy(outIcon, smdhBuf + 0x2040, 0x480);

    static const int langPrio[16] = {
        6, 11, 1, 0, 2, 3, 4, 5, 7, 8, 9, 10, 12, 13, 14, 15
    };

    for (int lang : langPrio) {
        const u8* slot = smdhBuf + 0x08 + lang * 0x200;
        std::string title = decodeUtf16LeToUtf8(slot, 0x40);
        if (!title.empty()) {
            outName = title;
            break;
        }
    }

    if (outName.empty()) {
        for (int lang : langPrio) {
            const u8* slot = smdhBuf + 0x08 + lang * 0x200 + 0x80;
            std::string title = decodeUtf16LeToUtf8(slot, 0x80);
            if (!title.empty()) {
                outName = title;
                break;
            }
        }
    }
    return true;
}

void sortGameItems(std::vector<GameItem>& games, SortMode mode) {
    if (mode == SORT_RECENT) {
        std::sort(games.begin(), games.end(),
            [](const GameItem& a, const GameItem& b) {
                return a.recentIndex < b.recentIndex;
            });
    } else if (mode == SORT_NAME) {
        std::sort(games.begin(), games.end(),
            [](const GameItem& a, const GameItem& b) {
                std::string la = toLowerStr(a.displayName);
                std::string lb = toLowerStr(b.displayName);
                if (la != lb) return la < lb;
                return a.titleId < b.titleId;
            });
    } else if (mode == SORT_TID) {
        std::sort(games.begin(), games.end(),
            [](const GameItem& a, const GameItem& b) {
                return a.titleId < b.titleId;
            });
    } else if (mode == SORT_INSTALL) {
        std::sort(games.begin(), games.end(),
            [](const GameItem& a, const GameItem& b) {
                return a.installIndex < b.installIndex;
            });
    }
}

bool promptSearchKeyword(std::string& outKeyword) {
    SwkbdState swkbd;
    char inputBuf[64] = { 0 };

    SwkbdType kbType = (g_lang == LANG_ZH)
        ? SWKBD_TYPE_NORMAL : SWKBD_TYPE_QWERTY;
    swkbdInit(&swkbd, kbType, 2, 60);
    swkbdSetHintText(&swkbd, tr().swkbdHint);
    u32 feat = SWKBD_ALLOW_HOME | SWKBD_ALLOW_RESET | SWKBD_ALLOW_POWER;
    if (g_lang == LANG_ZH) feat |= SWKBD_PREDICTIVE_INPUT;
    swkbdSetFeatures(&swkbd, feat);
    swkbdSetButton(&swkbd, SWKBD_BUTTON_LEFT, tr().swkbdCancel, false);
    swkbdSetButton(&swkbd, SWKBD_BUTTON_RIGHT, tr().swkbdSearch, true);

    SwkbdButton btn = swkbdInputText(&swkbd, inputBuf, sizeof(inputBuf));
    if (btn == SWKBD_BUTTON_RIGHT) {
        outKeyword = trim(std::string(inputBuf));
        return true;
    }
    return false;
}

std::string getSlotRootPath(const std::string& slotName,
                            const std::string& currentSlot) {
    return (slotName == currentSlot)
        ? std::string(N3DS_DIR)
        : (std::string(BANK_ROOT) + "/" + slotName);
}

std::string findId0Id1Subpath(const std::string& slotRoot) {
    DIR* d0 = opendir(slotRoot.c_str());
    if (!d0) return "";
    struct dirent* ent0;
    std::string fallback = "";

    while ((ent0 = readdir(d0)) != nullptr) {
        std::string id0 = ent0->d_name;
        if (!isHex32Name(id0)) continue;
        std::string id0Path = slotRoot + "/" + id0;
        if (!dirExists(id0Path.c_str())) continue;

        DIR* d1 = opendir(id0Path.c_str());
        if (!d1) continue;
        struct dirent* ent1;
        while ((ent1 = readdir(d1)) != nullptr) {
            std::string id1 = ent1->d_name;
            if (!isHex32Name(id1)) continue;
            std::string id1Path = id0Path + "/" + id1;
            if (!dirExists(id1Path.c_str())) continue;

            std::string cand = id0 + "/" + id1;
            if (fallback.empty()) fallback = cand;

            std::string appDir = id1Path + "/title/00040000";
            DIR* dApp = opendir(appDir.c_str());
            if (dApp) {
                bool hasGame = false;
                struct dirent* entApp;
                while ((entApp = readdir(dApp)) != nullptr) {
                    if (strlen(entApp->d_name) == 8) {
                        hasGame = true;
                        break;
                    }
                }
                closedir(dApp);
                if (hasGame) {
                    closedir(d1);
                    closedir(d0);
                    return cand;
                }
            }
        }
        closedir(d1);
    }
    closedir(d0);
    return fallback;
}

std::unordered_set<std::string>
listHex8Subdirs(const std::string& parentDir) {
    std::unordered_set<std::string> set;
    DIR* d = opendir(parentDir.c_str());
    if (!d) return set;
    struct dirent* ent;
    while ((ent = readdir(d)) != nullptr) {
        std::string name = ent->d_name;
        if (name.size() == 8) set.insert(name);
    }
    closedir(d);
    return set;
}

//8
void applyActiveSlotOrderIndices(std::vector<GameItem>& games) {
    std::unordered_map<u64, int> installOrderMap;
    std::vector<u64> installedOrder;

    u32 count = 0;
    if (R_SUCCEEDED(AM_GetTitleCount(MEDIATYPE_SD, &count)) &&
        count > 0) {
        std::vector<u64> tids(count);
        u32 readCount = 0;
        if (R_SUCCEEDED(AM_GetTitleList(
                &readCount, MEDIATYPE_SD, count, tids.data()))) {
            for (u32 i = 0; i < readCount; ++i) {
                u64 tid = tids[i];
                if ((tid >> 32) == 0x00040000ULL) {
                    installOrderMap[tid] = (int)installedOrder.size();
                    installedOrder.push_back(tid);
                }
            }
        }
    }

    std::unordered_map<u64, u32> lastPlayedTime;
    u32 extDataPath[3] = { MEDIATYPE_NAND, 0xF000000B, 0 };
    FS_Path archPath = {
        PATH_BINARY, sizeof(extDataPath), extDataPath
    };

    FS_Archive extArchive = 0;
    if (R_SUCCEEDED(FSUSER_OpenArchive(
            &extArchive, ARCHIVE_SHARED_EXTDATA, archPath))) {
        Handle dirHandle = 0;
        if (R_SUCCEEDED(FSUSER_OpenDirectory(
                &dirHandle, extArchive, fsMakePath(PATH_ASCII, "/")))) {
            FS_DirectoryEntry entries[16];
            u32 entriesRead = 0;
            while (R_SUCCEEDED(FSDIR_Read(
                    dirHandle, &entriesRead, 16, entries)) &&
                   entriesRead > 0) {
                for (u32 d = 0; d < entriesRead; ++d) {
                    char fname[64] = "/";
                    int pos = 1;
                    for (int k = 0; k < 60 &&
                         entries[d].name[k] != 0; ++k) {
                        fname[pos++] =
                            (char)(entries[d].name[k] & 0x7F);
                    }
                    fname[pos] = '\0';

                    Handle fh = 0;
                    if (R_SUCCEEDED(FSUSER_OpenFile(
                            &fh, extArchive,
                            fsMakePath(PATH_ASCII, fname),
                            FS_OPEN_READ, 0))) {
                        u64 fSize = 0;
                        FSFILE_GetSize(fh, &fSize);

                        if (fSize >= 24 && fSize <= 2 * 1024 * 1024) {
                            std::vector<u8> buf((size_t)fSize);
                            u32 bRead = 0;
                            if (R_SUCCEEDED(FSFILE_Read(
                                    fh, &bRead, 0,
                                    buf.data(), (u32)fSize))) {
                                for (size_t off = 0;
                                     off + 24 <= bRead; off += 4) {
                                    u64 tid = 0;
                                    memcpy(&tid, buf.data() + off, 8);

                                    if ((tid >> 32) == 0x00040000ULL &&
                                        installOrderMap.count(tid)) {
                                        u32 w[4] = { 0 };
                                        memcpy(w, buf.data() + off + 8,
                                               16);

                                        u64 nowMs = osGetTime();
                                        u32 nowSec =
                                            (nowMs > 3155673600000ULL)
                                            ? (u32)((nowMs -
                                              3155673600000ULL) / 1000)
                                            : 1600000000U;
                                        u32 maxTs = nowSec + 86400U;

                                        u32 bestTs = 0;
                                        for (u32 c : w) {
                                            if (c > 315000000U &&
                                                c <= maxTs &&
                                                c > bestTs) {
                                                bestTs = c;
                                            }
                                        }
                                        if (bestTs == 0) {
                                            bestTs = (u32)(off / 4);
                                        }
                                        if (!lastPlayedTime.count(tid) ||
                                            bestTs > lastPlayedTime[tid]) {
                                            lastPlayedTime[tid] = bestTs;
                                        }
                                    }
                                }
                            }
                        }
                        FSFILE_Close(fh);
                    }
                }
            }
            FSDIR_Close(dirHandle);
        }
        FSUSER_CloseArchive(extArchive);
    }

    std::vector<std::pair<u32, u64>> sortedPlayed;
    for (const auto& kv : lastPlayedTime) {
        sortedPlayed.push_back({ kv.second, kv.first });
    }
    std::sort(sortedPlayed.begin(), sortedPlayed.end(),
        [](const std::pair<u32, u64>& a,
           const std::pair<u32, u64>& b) {
            return a.first > b.first;
        });

    std::unordered_map<u64, int> recentRankMap;
    int rank = 0;
    for (const auto& item : sortedPlayed) {
        if (!recentRankMap.count(item.second)) {
            recentRankMap[item.second] = rank++;
        }
    }
    for (int i = (int)installedOrder.size() - 1; i >= 0; --i) {
        u64 tid = installedOrder[i];
        if (!recentRankMap.count(tid)) {
            recentRankMap[tid] = rank++;
        }
    }

    for (size_t i = 0; i < games.size(); ++i) {
        u64 tid = games[i].titleId;
        games[i].installIndex = installOrderMap.count(tid)
            ? installOrderMap[tid] : (int)(100000 + i);
        games[i].recentIndex = recentRankMap.count(tid)
            ? recentRankMap[tid] : (int)(100000 + i);
    }
}

bool lumaTitleDirHasOtherEntries(const std::string& titleId);

std::vector<GameItem> scanSlotGamesWithCache(
    const std::string& slotName,
    const std::string& currentSlot,
    std::unordered_map<std::string, std::string>& cacheMap,
    std::unordered_map<std::string, std::vector<u16>>& iconMap) {
    std::vector<GameItem> games;
    std::string slotRoot = getSlotRootPath(slotName, currentSlot);
    std::string idSub = findId0Id1Subpath(slotRoot);
    if (idSub.empty()) return games;

    std::string baseDir = slotRoot + "/" + idSub + "/title";
    auto appIds = listHex8Subdirs(baseDir + "/00040000");
    if (appIds.empty()) return games;
    auto updIds = listHex8Subdirs(baseDir + "/0004000e");
    auto dlcIds = listHex8Subdirs(baseDir + "/0004008c");

    u64 selfTid = 0;
    APT_GetProgramID(&selfTid);

    bool isActiveSlot = (slotName == currentSlot);
    int total = (int)appIds.size();
    int idx = 0;

    for (const std::string& lowId : appIds) {
        idx++;
        bool validHex = true;
        for (char c : lowId) {
            if (!isxdigit((unsigned char)c)) {
                validHex = false;
                break;
            }
        }
        if (!validHex) continue;

        std::string fullId = "00040000" + toUpperStr(lowId);
        u64 titleId = strtoull(fullId.c_str(), nullptr, 16);
        if (titleId == selfTid || titleId == 0x0004000000F3DB50ULL)
            continue;

        GameItem item;
        item.slotName = slotName;
        item.fullTitleId = fullId;
        item.lowTitleId = lowId;
        item.titleId = titleId;
        item.recentIndex = idx;
        item.installIndex = idx;
        item.hasUpdate = (updIds.count(lowId) > 0);
        item.hasDlc = (dlcIds.count(lowId) > 0);
        item.hasLuma = false;
        item.lumaChecked = false;
        item.hasIcon = false;
        memset(item.smallIcon, 0, sizeof(item.smallIcon));

        bool hasName = (cacheMap.count(fullId) > 0);
        bool hasIcon = (iconMap.count(fullId) > 0);

        item.displayName = hasName ? cacheMap[fullId] : fullId;
        if (hasIcon) {
            memcpy(item.smallIcon, iconMap[fullId].data(),
                   24 * 24 * sizeof(u16));
            item.hasIcon = true;
        }

        if (isActiveSlot && (!hasName || !hasIcon)) {
            u8* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT,
                                       nullptr, nullptr);
            if (fb) {
                clearScreen(fb, COL_BG);
                char msg[96];
                snprintf(msg, sizeof(msg), tr().cachingFmt,
                         slotName.c_str(), idx, total);
                drawMedText(fb, 24, 100, msg, COL_YELLOW);
                gfxFlushBuffers();
                gfxSwapBuffers();
            }

            std::string smdhName;
            u16 tmpIcon[24 * 24];
            if (loadGameSMDHInfo(titleId, tmpIcon, smdhName)) {
                if (!hasIcon) {
                    memcpy(item.smallIcon, tmpIcon,
                           24 * 24 * sizeof(u16));
                    item.hasIcon = true;
                    appendIconCache(fullId, tmpIcon);
                    iconMap[fullId] = std::vector<u16>(
                        tmpIcon, tmpIcon + 24 * 24);
                }
                if (!hasName && !smdhName.empty()) {
                    item.displayName = smdhName;
                    appendTitleCache(fullId, smdhName);
                    cacheMap[fullId] = smdhName;
                }
            }
        }
        games.push_back(item);
    }

    if (isActiveSlot) {
        applyActiveSlotOrderIndices(games);
        sortGameItems(games, SORT_RECENT);
    } else {
        sortGameItems(games, SORT_NAME);
    }
    return games;
}

//9
std::vector<GameItem> scanSlotGames(const std::string& slotName,
                                    const std::string& currentSlot) {
    auto cacheMap = loadTitleCacheMap();
    auto iconMap = loadAllCachedIcons();
    return scanSlotGamesWithCache(slotName, currentSlot,
                                  cacheMap, iconMap);
}

std::vector<GameItem> searchAllSlotsGames(
    const std::vector<SlotItem>& slots,
    const std::string& currentSlot,
    const std::string& keyword) {
    std::vector<GameItem> matches;
    auto cacheMap = loadTitleCacheMap();
    auto iconMap = loadAllCachedIcons();

    for (const auto& slot : slots) {
        if (!slot.exists && slot.folderName != currentSlot) continue;
        auto list = scanSlotGamesWithCache(
            slot.folderName, currentSlot, cacheMap, iconMap);
        for (const auto& g : list) {
            if (keyword.empty() ||
                containsIgnoreCase(g.displayName, keyword) ||
                containsIgnoreCase(g.fullTitleId, keyword)) {
                matches.push_back(g);
            }
        }
    }

    std::sort(matches.begin(), matches.end(),
        [](const GameItem& a, const GameItem& b) {
            if (a.displayName != b.displayName)
                return a.displayName < b.displayName;
            return a.slotName < b.slotName;
        });
    return matches;
}

std::string readCurrentSlot() {
    FILE* f = fopen(INI_PATH, "r");
    if (!f) return "Slot1";

    char line[256];
    std::string current = "Slot1";
    while (fgets(line, sizeof(line), f)) {
        std::string str(line);
        size_t eqPos = str.find('=');
        if (eqPos == std::string::npos) continue;

        std::string key = trim(str.substr(0, eqPos));
        std::string val = trim(str.substr(eqPos + 1));

        if (key == "FOLDER_SLOT" && !val.empty()) {
            current = isdigit((unsigned char)val[0])
                      ? ("Slot" + val) : val;
        } else if ((key == "CURRENT_SLOT" || key == "Slot") &&
                   !val.empty()) {
            current = val;
        } else if (key == "LANG" && !val.empty()) {
            g_lang = (toUpperStr(val) == "EN") ? LANG_EN : LANG_ZH;
        }
    }
    fclose(f);
    return current;
}

void writeCurrentSlot(const std::string& slotName) {
    ensureDir(BANK_ROOT);
    FILE* f = fopen(INI_PATH, "w");
    if (!f) return;

    const char* langStr = (g_lang == LANG_ZH) ? "ZH" : "EN";
    if (slotName.rfind("Slot", 0) == 0 && slotName.size() > 4) {
        std::string numPart = slotName.substr(4);
        fprintf(f, "[3DSBANK]\nFOLDER_SLOT = %s\nLANG = %s\n",
                numPart.c_str(), langStr);
    } else {
        fprintf(f, "[3DSBANK]\nFOLDER_SLOT = %s\nLANG = %s\n",
                slotName.c_str(), langStr);
    }
    fclose(f);
}

bool fileExists(const char* path) {
    struct stat st;
    return (stat(path, &st) == 0 && S_ISREG(st.st_mode));
}

void loadSlotIcon(SlotItem& item, const std::string& currentSlot);

static bool readWholeFile(const std::string& path,
                          std::vector<u8>& out,
                          size_t maxBytes = 4 * 1024 * 1024) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || (size_t)sz > maxBytes) {
        fclose(f);
        return false;
    }
    out.resize((size_t)sz);
    size_t n = fread(out.data(), 1, (size_t)sz, f);
    fclose(f);
    return n == (size_t)sz;
}

static bool writeBytesToFile(const std::string& path,
                             const std::vector<u8>& data) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    bool ok = (fwrite(data.data(), 1, data.size(), f) == data.size());
    fclose(f);
    return ok;
}


//10
static bool getActiveThemeCacheBuffer(std::vector<u8>& outCache) {
    static const u32 extIds[] = {
        0x000002cc, 0x000002cd, 0x000002ce,
        0x000002cf, 0x000002d0, 0x000002d1
    };
    const char* cacheFiles[2] = {
        "/BodyCache.bin", "/BodyCache_rd.bin"
    };

    for (u32 extId : extIds) {
        u32 pathData[3] = { MEDIATYPE_SD, extId, 0 };
        FS_Path archPath = {
            PATH_BINARY, sizeof(pathData), pathData
        };

        FS_Archive extArchive = 0;
        if (R_FAILED(FSUSER_OpenArchive(
                &extArchive, ARCHIVE_EXTDATA, archPath))) {
            continue;
        }

        for (const char* cf : cacheFiles) {
            Handle fh = 0;
            if (R_SUCCEEDED(FSUSER_OpenFile(
                    &fh, extArchive, fsMakePath(PATH_ASCII, cf),
                    FS_OPEN_READ, 0))) {
                u64 fileSize = 0;
                FSFILE_GetSize(fh, &fileSize);
                if (fileSize >= 1024) {
                    u32 readLen = (fileSize > 0x150000ULL)
                                  ? 0x150000U : (u32)fileSize;
                    outCache.resize(readLen);
                    u32 bytesRead = 0;
                    if (R_SUCCEEDED(FSFILE_Read(
                            fh, &bytesRead, 0,
                            outCache.data(), readLen)) &&
                        bytesRead >= 1024) {
                        outCache.resize(bytesRead);
                        size_t lim = std::min((size_t)256,
                                              outCache.size());
                        for (size_t i = 0; i < lim; ++i) {
                            if (outCache[i] != 0) {
                                FSFILE_Close(fh);
                                FSUSER_CloseArchive(extArchive);
                                return true;
                            }
                        }
                    }
                }
                FSFILE_Close(fh);
            }
        }
        FSUSER_CloseArchive(extArchive);
    }
    return false;
}

static void writeBe32(u8* dst, u32 val) {
    dst[0] = (u8)((val >> 24) & 0xFF);
    dst[1] = (u8)((val >> 16) & 0xFF);
    dst[2] = (u8)((val >> 8) & 0xFF);
    dst[3] = (u8)(val & 0xFF);
}

static u32 pngCrc32(const u8* buf, size_t len) {
    u32 c = 0xFFFFFFFFU;
    for (size_t i = 0; i < len; ++i) {
        c ^= buf[i];
        for (int k = 0; k < 8; ++k) {
            c = (c & 1) ? (0xEDB88320U ^ (c >> 1)) : (c >> 1);
        }
    }
    return c ^ 0xFFFFFFFFU;
}

static void appendPngChunk(std::vector<u8>& png, const char type[4],
                           const u8* data, u32 len) {
    u8 lenBytes[4];
    writeBe32(lenBytes, len);
    png.insert(png.end(), lenBytes, lenBytes + 4);
    size_t crcStart = png.size();
    png.insert(png.end(), (const u8*)type, (const u8*)type + 4);
    if (len > 0 && data) png.insert(png.end(), data, data + len);
    u32 crc = pngCrc32(png.data() + crcStart, 4 + len);
    u8 crcBytes[4];
    writeBe32(crcBytes, crc);
    png.insert(png.end(), crcBytes, crcBytes + 4);
}

static bool saveRgb888ToPng(const std::string& outPath,
                            const u8* rgb, int w, int h) {
    std::vector<u8> raw;
    size_t rowBytes = (size_t)w * 3;
    raw.reserve((size_t)h * (rowBytes + 1));
    for (int y = 0; y < h; ++y) {
        raw.push_back(0);
        const u8* row = rgb + y * rowBytes;
        raw.insert(raw.end(), row, row + rowBytes);
    }

    std::vector<u8> zlibStream = { 0x78, 0x01 };
    size_t pos = 0;
    u32 s1 = 1, s2 = 0;
    for (u8 b : raw) {
        s1 = (s1 + b) % 65521U;
        s2 = (s2 + s1) % 65521U;
    }
    while (pos < raw.size()) {
        size_t chunk = std::min((size_t)65535, raw.size() - pos);
        u8 bfinal = (pos + chunk >= raw.size()) ? 1 : 0;
        zlibStream.push_back(bfinal);
        u16 len = (u16)chunk, nlen = (u16)~len;
        zlibStream.push_back((u8)(len & 0xFF));
        zlibStream.push_back((u8)((len >> 8) & 0xFF));
        zlibStream.push_back((u8)(nlen & 0xFF));
        zlibStream.push_back((u8)((nlen >> 8) & 0xFF));
        zlibStream.insert(zlibStream.end(),
                          raw.begin() + pos,
                          raw.begin() + pos + chunk);
        pos += chunk;
    }
    u8 adler[4];
    writeBe32(adler, (s2 << 16) | s1);
    zlibStream.insert(zlibStream.end(), adler, adler + 4);

    static const u8 sig[8] = {
        137, 80, 78, 71, 13, 10, 26, 10
    };
    std::vector<u8> png(sig, sig + 8);
    u8 ihdr[13] = { 0 };
    writeBe32(ihdr, (u32)w);
    writeBe32(ihdr + 4, (u32)h);
    ihdr[8] = 8;
    ihdr[9] = 2;
    appendPngChunk(png, "IHDR", ihdr, 13);
    appendPngChunk(png, "IDAT", zlibStream.data(),
                   (u32)zlibStream.size());
    appendPngChunk(png, "IEND", nullptr, 0);

    return writeBytesToFile(outPath, png);
}
//11
static bool decodeSmdhBufferToPng(const std::vector<u8>& smdhBuf,
                                  const std::string& outPngPath) {
    if (smdhBuf.size() < 0x36C0 ||
        memcmp(smdhBuf.data(), "SMDH", 4) != 0) return false;

    static const u8 tileOrder[64] = {
         0,  1,  4,  5, 16, 17, 20, 21,
         2,  3,  6,  7, 18, 19, 22, 23,
         8,  9, 12, 13, 24, 25, 28, 29,
        10, 11, 14, 15, 26, 27, 30, 31,
        32, 33, 36, 37, 48, 49, 52, 53,
        34, 35, 38, 39, 50, 51, 54, 55,
        40, 41, 44, 45, 56, 57, 60, 61,
        42, 43, 46, 47, 58, 59, 62, 63
    };

    const int size = 48;
    const u16* srcMorton = (const u16*)(smdhBuf.data() + 0x24C0);
    std::vector<u8> rgb(size * size * 3);

    int tiles = size / 8;
    for (int ty = 0; ty < tiles; ++ty) {
        for (int tx = 0; tx < tiles; ++tx) {
            int tileIdx = ty * tiles + tx;
            for (int i = 0; i < 64; ++i) {
                u16 c = srcMorton[tileIdx * 64 + tileOrder[i]];
                int px = tx * 8 + (i % 8);
                int py = ty * 8 + (i / 8);
                size_t dstIdx = (py * size + px) * 3;
                rgb[dstIdx + 0] = (u8)(((c >> 11) & 0x1F) * 255 / 31);
                rgb[dstIdx + 1] = (u8)(((c >> 5)  & 0x3F) * 255 / 63);
                rgb[dstIdx + 2] = (u8)(( c        & 0x1F) * 255 / 31);
            }
        }
    }
    return saveRgb888ToPng(outPngPath, rgb.data(), size, size);
}

bool copyActiveAnemoneIconToSlot(SlotItem& targetSlot,
                                 const std::string& currentSlot,
                                 std::string& outMsg) {
    std::vector<u8> cacheBuf;
    if (!getActiveThemeCacheBuffer(cacheBuf)) {
        outMsg = (g_lang == LANG_ZH)
            ? "未读取到当前主题缓存！"
            : "No active theme cache in Extdata!";
        return false;
    }

    DIR* dir = opendir("sdmc:/Themes");
    if (!dir) {
        outMsg = (g_lang == LANG_ZH)
            ? "未找到 sdmc:/Themes 目录！"
            : "sdmc:/Themes folder not found!";
        return false;
    }

    std::string slotRoot = getSlotRootPath(targetSlot.folderName,
                                           currentSlot);
    ensureDirRecursive(slotRoot);
    std::string dstIconPath = slotRoot + "/icon.png";

    bool matched = false, wroteIcon = false;
    struct dirent* ent;

    while ((ent = readdir(dir)) != nullptr) {
        if (ent->d_name[0] == '.') continue;
        std::string fullPath = std::string("sdmc:/Themes/") +
                               ent->d_name;
        if (!dirExists(fullPath.c_str())) continue;

        std::vector<u8> bodyBuf;
        if (!readWholeFile(fullPath + "/body_LZ.bin", bodyBuf))
            continue;

        if (bodyBuf.size() <= cacheBuf.size() &&
            memcmp(cacheBuf.data(), bodyBuf.data(),
                   bodyBuf.size()) == 0) {
            matched = true;
            std::vector<u8> iconData;
            if (readWholeFile(fullPath + "/icon.png", iconData)) {
                wroteIcon = writeBytesToFile(dstIconPath, iconData);
            } else if (readWholeFile(fullPath + "/info.smdh",
                                     iconData)) {
                wroteIcon = decodeSmdhBufferToPng(iconData,
                                                  dstIconPath);
            }
            break;
        }
    }
    closedir(dir);

    if (!matched) {
        outMsg = (g_lang == LANG_ZH)
            ? "未在 /Themes 中匹配到当前主题！"
            : "Active theme not matched in /Themes!";
        return false;
    }
    if (!wroteIcon) {
        outMsg = (g_lang == LANG_ZH)
            ? "该主题缺少 icon.png 或 info.smdh！"
            : "Matched theme has no icon/smdh!";
        return false;
    }

    targetSlot.exists = true;
    loadSlotIcon(targetSlot, currentSlot);
    outMsg = ((g_lang == LANG_ZH) ? "已复制图标 -> " : "Icon copied -> ")
             + targetSlot.folderName;
    return true;
}

void loadSlotIcon(SlotItem& item, const std::string& currentSlot) {
    item.hasIcon = false;
    memset(item.iconPixels, 0, sizeof(item.iconPixels));

    std::string primaryPath =
        getSlotRootPath(item.folderName, currentSlot) + "/icon.png";
    if (loadPngTo24x24Rgb565(primaryPath, item.iconPixels)) {
        item.hasIcon = true;
        return;
    }

    if (item.folderName == currentSlot) {
        std::string fallbackPath = std::string(BANK_ROOT) + "/" +
                                   item.folderName + "/icon.png";
        if (loadPngTo24x24Rgb565(fallbackPath, item.iconPixels)) {
            item.hasIcon = true;
        }
    }
}

std::vector<SlotItem> getSlots(const std::string& currentSlot) {
    std::vector<SlotItem> list;
    ensureDir(BANK_ROOT);

    SlotItem activeItem;
    activeItem.folderName = currentSlot;
    activeItem.exists = true;
    loadSlotIcon(activeItem, currentSlot);
    list.push_back(activeItem);

    DIR* dir = opendir(BANK_ROOT);
    if (dir) {
        struct dirent* ent;
        while ((ent = readdir(dir)) != nullptr) {
            if (ent->d_name[0] == '.' || ent->d_name[0] == '_') continue; // 忽略 _template
            std::string name = ent->d_name;
            std::string fullPath = std::string(BANK_ROOT) + "/" + name;
            if (dirExists(fullPath.c_str()) && name != currentSlot) {
                SlotItem item;
                item.folderName = name;
                item.exists = true;
                loadSlotIcon(item, currentSlot);
                list.push_back(item);
            }
        }
        closedir(dir);
    }

    std::sort(list.begin(), list.end(),
        [](const SlotItem& a, const SlotItem& b) {
            return a.folderName < b.folderName;
        });
    return list;
}

bool switchSlot(const std::string& currentSlot,
                const std::string& targetSlot,
                std::string& errMsg) {
    if (currentSlot == targetSlot) {
        errMsg = (g_lang == LANG_ZH)
            ? "该槽位已处于激活状态！" : "Already active!";
        return false;
    }

    std::string backupPath = std::string(BANK_ROOT) + "/" + currentSlot;
    std::string targetPath = std::string(BANK_ROOT) + "/" + targetSlot;

    if (dirExists(N3DS_DIR) && dirExists(backupPath.c_str())) {
        errMsg = ((g_lang == LANG_ZH) ? "目录冲突: " : "Conflict: ")
                 + currentSlot;
        return false;
    }

    bool targetExists = dirExists(targetPath.c_str());

    // 1. 移走当前槽位
    if (dirExists(N3DS_DIR)) {
        if (rename(N3DS_DIR, backupPath.c_str()) != 0) {
            errMsg = ((g_lang == LANG_ZH)
                ? "移动失败 -> " : "Move failed -> ") + currentSlot;
            return false;
        }
    }

    // 2. 切入目标槽位
    if (targetExists) {
        // 已有槽位：直接重命名恢复
        if (rename(targetPath.c_str(), N3DS_DIR) != 0) {
            rename(backupPath.c_str(), N3DS_DIR);
            errMsg = (g_lang == LANG_ZH)
                ? "移动失败 -> N3DS" : "Move failed -> N3DS";
            return false;
        }
    } else if (dirExists(TEMPLATE_DIR)) {
        // 新建空槽位 + 已有模板：直接克隆 _template -> Nintendo 3DS！
        u8* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, nullptr, nullptr);
        if (fb) {
            clearScreen(fb, COL_BG);
            drawMedText(fb, 24, 100, (g_lang == LANG_ZH)
                ? "正在从工具模板克隆新槽位..."
                : "Cloning new slot from template...",
                COL_CYAN);
            gfxFlushBuffers();
            gfxSwapBuffers();
        }

        if (!copyDirRecursive(TEMPLATE_DIR, N3DS_DIR)) {
            deleteDirKernelFast(N3DS_DIR);
            rename(backupPath.c_str(), N3DS_DIR);
            errMsg = (g_lang == LANG_ZH)
                ? "克隆工具模板失败！" : "Failed to clone template!";
            return false;
        }
    } else {
        // 新建空槽位 + 尚无模板：创建空目录并写入首次初始化标记
        ensureDir(N3DS_DIR);
        ensureDir(BANK_ROOT);
        FILE* f = fopen(INIT_FLAG, "w");
        if (f) {
            fprintf(f, "1\n");
            fclose(f);
        }
    }

    writeCurrentSlot(targetSlot);
    return true;
}

//12
bool launchTitle(u64 titleId, std::string& msg) {
    u8 param[0x300];
    u8 hmac[0x20];
    memset(param, 0, sizeof(param));
    memset(hmac, 0, sizeof(hmac));

    Result res = APT_PrepareToDoApplicationJump(
        0, titleId, MEDIATYPE_SD);
    if (R_FAILED(res)) {
        char buf[64];
        snprintf(buf, sizeof(buf), "Prep Err: %08lX", res);
        msg = std::string(buf);
        return false;
    }

    res = APT_DoApplicationJump(param, sizeof(param), hmac);
    if (R_FAILED(res)) {
        char buf[64];
        snprintf(buf, sizeof(buf), "Jump Err: %08lX", res);
        msg = std::string(buf);
        return false;
    }
    return true;
}

std::string toSdmcRelPath(const std::string& fullPath) {
    if (fullPath.rfind("sdmc:", 0) == 0) return fullPath.substr(5);
    return fullPath;
}

static std::vector<u16> utf8ToFsUtf16(const std::string& utf8Path) {
    std::string rel = toSdmcRelPath(utf8Path);
    while (rel.size() > 1 && rel.back() == '/') rel.pop_back();
    std::vector<u16> out(rel.size() + 1, 0);
    ssize_t len = utf8_to_utf16(
        out.data(), (const uint8_t*)rel.c_str(), rel.size());
    if (len < 0) len = 0;
    out[len] = 0;
    out.resize((size_t)len + 1);
    return out;
}

Result deleteDirKernelFast(const std::string& dirPath) {
    if (!dirExists(dirPath.c_str())) return 0;

    std::vector<u16> u16Path = utf8ToFsUtf16(dirPath);
    FS_Path fsPath = {
        PATH_UTF16, (u32)(u16Path.size() * sizeof(u16)), u16Path.data()
    };

    FS_Archive sdmcArchive = 0;
    Result res = FSUSER_OpenArchive(
        &sdmcArchive, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""));
    if (R_SUCCEEDED(res)) {
        res = FSUSER_DeleteDirectoryRecursively(sdmcArchive, fsPath);
        FSUSER_CloseArchive(sdmcArchive);
    }
    return res;
}

bool checkLumaTitleDir(const std::string& dirPath) {
    DIR* dir = opendir(dirPath.c_str());
    if (!dir) return false;

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        std::string name = entry->d_name;
        if (name == "." || name == "..") continue;
        if (toLowerStr(name) != "locale.txt") {
            closedir(dir);
            return true;
        }
    }
    closedir(dir);
    return false;
}

bool lumaTitleDirHasOtherEntries(const std::string& titleId) {
    std::string up = toUpperStr(titleId);
    std::string lo = toLowerStr(titleId);
    if (checkLumaTitleDir("sdmc:/luma/titles/" + up)) return true;
    if (up != lo && checkLumaTitleDir("sdmc:/luma/titles/" + lo))
        return true;
    return false;
}

bool cleanLumaPatchInDir(const std::string& titleDir) {
    if (!dirExists(titleDir.c_str())) return true;

    std::string romfsDir = titleDir + "/romfs";
    if (dirExists(romfsDir.c_str())) {
        if (R_FAILED(deleteDirKernelFast(romfsDir))) return false;
    }

    std::string codeBin = titleDir + "/code.bin";
    if (fileExists(codeBin.c_str())) unlink(codeBin.c_str());

    std::string codeIps = titleDir + "/code.ips";
    if (fileExists(codeIps.c_str())) unlink(codeIps.c_str());

    rmdir(titleDir.c_str());
    return true;
}

bool cleanLumaTitleDir(u64 titleId) {
    char up[32], lo[32];
    snprintf(up, sizeof(up), "%016llX", (unsigned long long)titleId);
    snprintf(lo, sizeof(lo), "%016llx", (unsigned long long)titleId);

    bool ok1 = cleanLumaPatchInDir(
        std::string("sdmc:/luma/titles/") + up);
    bool ok2 = true;
    if (strcmp(up, lo) != 0) {
        ok2 = cleanLumaPatchInDir(
            std::string("sdmc:/luma/titles/") + lo);
    }
    return ok1 && ok2;
}

bool deleteTitleOptions(u64 titleId, int mode, std::string& msg) {
    if (mode == 2) {
        Result res = AM_DeleteTitle(MEDIATYPE_SD, titleId);
        if (R_FAILED(res)) {
            char buf[64];
            snprintf(buf, sizeof(buf), "Err: %08lX", res);
            msg = std::string(buf);
            return false;
        }
        msg = (g_lang == LANG_ZH)
            ? "已删除游戏（保留票据）！"
            : "Deleted Title (Ticket Kept)!";
        return true;
    }

    u64 lowId = titleId & 0x00000000FFFFFFFFULL;
    u64 updateTid = 0x0004000E00000000ULL | lowId;
    u64 dlcTid = 0x0004008C00000000ULL | lowId;
    if (mode == 3) {
        AM_DeleteTitle(MEDIATYPE_SD, updateTid);
        AM_DeleteTicket(updateTid);
        msg = (g_lang == LANG_ZH)
            ? "已删除更新补丁！" : "Deleted Updates!";
        return true;
    }
    if (mode == 4) {
        AM_DeleteTitle(MEDIATYPE_SD, dlcTid);
        AM_DeleteTicket(dlcTid);
        msg = (g_lang == LANG_ZH)
            ? "已删除 DLC！" : "Deleted DLC!";
        return true;
    }
    if (mode == 5) {
        if (!cleanLumaTitleDir(titleId)) {
            msg = (g_lang == LANG_ZH)
                ? "清理 Luma 补丁失败！" : "Failed to clean Luma!";
            return false;
        }
        msg = (g_lang == LANG_ZH)
            ? "已清理 Luma 补丁！" : "Cleaned Luma!";
        return true;
    }

    Result resTitle = AM_DeleteTitle(MEDIATYPE_SD, titleId);
    Result resTicket = AM_DeleteTicket(titleId);
    if (R_FAILED(resTitle) && R_FAILED(resTicket)) {
        char buf[64];
        snprintf(buf, sizeof(buf), "Err: %08lX", resTitle);
        msg = std::string(buf);
        return false;
    }

    if (mode == 0) {
        AM_DeleteTitle(MEDIATYPE_SD, updateTid);
        AM_DeleteTicket(updateTid);
        AM_DeleteTitle(MEDIATYPE_SD, dlcTid);
        AM_DeleteTicket(dlcTid);
        cleanLumaTitleDir(titleId);
        msg = (g_lang == LANG_ZH)
            ? "已彻底删除游戏/更新/DLC及Luma！"
            : "Deleted Game, Upd, DLC & Luma!";
    } else {
        msg = (g_lang == LANG_ZH)
            ? "已删除游戏及票据！"
            : "Deleted Game & Ticket!";
    }
    return true;
}
static const char* TEMPLATE_DIR = "sdmc:/3DSBank/_template";
static const char* TOOLS_DIR    = "sdmc:/3DSBank/tools";
static const char* INIT_FLAG    = "sdmc:/3DSBank/init_template.flag";

bool copyFileChunked(const std::string& srcPath, const std::string& dstPath) {
    FILE* fSrc = fopen(srcPath.c_str(), "rb");
    if (!fSrc) return false;
    FILE* fDst = fopen(dstPath.c_str(), "wb");
    if (!fDst) {
        fclose(fSrc);
        return false;
    }

    std::vector<u8> buf(64 * 1024);
    size_t n = 0;
    bool ok = true;
    while ((n = fread(buf.data(), 1, buf.size(), fSrc)) > 0) {
        if (fwrite(buf.data(), 1, n, fDst) != n) {
            ok = false;
            break;
        }
    }
    fclose(fSrc);
    fclose(fDst);
    return ok;
}

bool copyDirRecursive(const std::string& srcDir, const std::string& dstDir) {
    DIR* dir = opendir(srcDir.c_str());
    if (!dir) return false;
    ensureDirRecursive(dstDir);

    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        std::string name = ent->d_name;
        if (name == "." || name == "..") continue;

        std::string sPath = srcDir + "/" + name;
        std::string dPath = dstDir + "/" + name;

        if (dirExists(sPath.c_str())) {
            if (!copyDirRecursive(sPath, dPath)) {
                closedir(dir);
                return false;
            }
        } else {
            if (!copyFileChunked(sPath, dPath)) {
                closedir(dir);
                return false;
            }
        }
    }
    closedir(dir);
    return true;
}

bool installCiaFile(const std::string& ciaPath) {
    FILE* f = fopen(ciaPath.c_str(), "rb");
    if (!f) return false;

    fseek(f, 0, SEEK_END);
    u64 fileSize = (u64)ftell(f);
    fseek(f, 0, SEEK_SET);

    Handle ciaHandle = 0;
    if (R_FAILED(AM_StartCiaInstall(MEDIATYPE_SD, &ciaHandle))) {
        fclose(f);
        return false;
    }

    std::vector<u8> buf(128 * 1024);
    u64 offset = 0;
    while (offset < fileSize) {
        size_t toRead = (size_t)std::min((u64)buf.size(), fileSize - offset);
        size_t n = fread(buf.data(), 1, toRead, f);
        if (n == 0) break;

        u32 written = 0;
        if (R_FAILED(FSFILE_Write(ciaHandle, &written, offset,
                                  buf.data(), (u32)n, FS_WRITE_FLUSH))) {
            AM_CancelCIAInstall(ciaHandle);
            fclose(f);
            return false;
        }
        offset += written;
    }
    fclose(f);

    return R_SUCCEEDED(AM_FinishCiaInstall(ciaHandle));
}

void processAutoTemplateSetup() {
    if (!fileExists(INIT_FLAG)) return;

    DIR* dir = opendir(TOOLS_DIR);
    std::vector<std::string> ciaFiles;
    if (dir) {
        struct dirent* ent;
        while ((ent = readdir(dir)) != nullptr) {
            std::string name = ent->d_name;
            if (name.size() > 4 &&
                toLowerStr(name.substr(name.size() - 4)) == ".cia") {
                ciaFiles.push_back(std::string(TOOLS_DIR) + "/" + name);
            }
        }
        closedir(dir);
    }

    for (size_t i = 0; i < ciaFiles.size(); ++i) {
        u8* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, nullptr, nullptr);
        if (fb) {
            clearScreen(fb, COL_BG);
            char msg[128];
            snprintf(msg, sizeof(msg), (g_lang == LANG_ZH)
                ? "正在初始化工具并生成模板 (%d/%d)..."
                : "Installing tools & building template (%d/%d)...",
                (int)(i + 1), (int)ciaFiles.size());
            drawMedText(fb, 24, 90, msg, COL_YELLOW);
            drawMedText(fb, 24, 118, ciaFiles[i], COL_CYAN, 380);
            gfxFlushBuffers();
            gfxSwapBuffers();
        }
        installCiaFile(ciaFiles[i]);
    }

    // 安装完工具后，将当前纯净的 Nintendo 3DS 目录保存为 _template
    if (!ciaFiles.empty() && dirExists(N3DS_DIR)) {
        u8* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, nullptr, nullptr);
        if (fb) {
            clearScreen(fb, COL_BG);
            drawMedText(fb, 24, 100, (g_lang == LANG_ZH)
                ? "正在保存纯净工具模板，请稍候..."
                : "Saving base tool template, please wait...",
                COL_GREEN);
            gfxFlushBuffers();
            gfxSwapBuffers();
        }
        deleteDirKernelFast(TEMPLATE_DIR);
        copyDirRecursive(N3DS_DIR, TEMPLATE_DIR);
    }

    unlink(INIT_FLAG);
}

//13
void renderMainUI(const std::vector<SlotItem>& slots, int cursor,
                  const std::string& currentSlot,
                  const std::string& statusMsg) {
    u8* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, nullptr, nullptr);
    clearScreen(fb, COL_BG);

    drawMedText(fb, 10, 6,
                "Fast3DSBank  [" + currentSlot + "]", COL_CYAN);
    drawRect(fb, 8, 23, 384, 1, COL_GRAY);

    int maxVis = 6;
    int startIdx = (cursor >= maxVis) ? (cursor - maxVis + 1) : 0;
    int endIdx = std::min((int)slots.size(), startIdx + maxVis);

    int rowY = 30;
    for (int i = startIdx; i < endIdx; ++i) {
        bool isSel = (i == cursor);
        bool isCur = (slots[i].folderName == currentSlot);

        if (isSel) {
            drawRect(fb, 8, rowY - 1, 384, 26, COL_SEL_BG);
            drawMedText(fb, 10, rowY + 6, ">", COL_YELLOW);
        }

        drawLinearIcon24(fb, 24, rowY,
                         slots[i].iconPixels, slots[i].hasIcon);
        drawMedText(fb, 54, rowY + 6, slots[i].folderName,
                    isSel ? COL_YELLOW : COL_WHITE, 255);

        if (isCur) {
            drawMedText(fb, 260, rowY + 6,
                        tr().activeTag, COL_GREEN);
        } else if (slots[i].exists) {
            drawMedText(fb, 260, rowY + 6,
                        tr().readyTag, COL_CYAN);
        } else {
            drawMedText(fb, 260, rowY + 6,
                        tr().newTag, COL_GRAY);
        }
        rowY += 27;
    }

    drawRect(fb, 8, 195, 384, 1, COL_GRAY);
    if (!statusMsg.empty()) {
        drawMedText(fb, 10, 201, statusMsg, COL_GREEN, 390);
    } else {
        drawMedText(fb, 10, 201, tr().searchHint, COL_CYAN, 390);
    }

    bool isSelAct = (!slots.empty() &&
                     slots[cursor].folderName == currentSlot);
    drawMedText(fb, 10, 221,
                isSelAct ? tr().mainHelpAct : tr().mainHelpInact,
                COL_WHITE, 390);

    gfxFlushBuffers();
    gfxSwapBuffers();
}

void renderGamesUI(const std::string& headerTitle,
                   std::vector<GameItem>& games,
                   int gameCursor, bool isSearchMode,
                   bool isActiveSlot, const std::string& currentSlot,
                   SortMode sortMode, bool confirmDelete,
                   const std::string& statusMsg) {
    u8* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, nullptr, nullptr);
    clearScreen(fb, COL_BG);

    char headerBuf[96];
    if (isActiveSlot && !isSearchMode) {
        const char* sortLabel = tr().sortNames[(int)sortMode];
        snprintf(headerBuf, sizeof(headerBuf), "%s (%d/%d) [%s]",
                 headerTitle.c_str(),
                 games.empty() ? 0 : gameCursor + 1,
                 (int)games.size(), sortLabel);
    } else {
        snprintf(headerBuf, sizeof(headerBuf), "%s (%d/%d)",
                 headerTitle.c_str(),
                 games.empty() ? 0 : gameCursor + 1,
                 (int)games.size());
    }
    drawMedText(fb, 10, 4, headerBuf, COL_CYAN, 390);
    drawRect(fb, 8, 23, 384, 1, COL_GRAY);

    if (games.empty()) {
        drawMedText(fb, 20, 95,
                    isSearchMode ? tr().noMatchGames
                                 : tr().noSlotGames,
                    COL_GRAY);
    } else {
        int maxVis = 6;
        int startIdx = (gameCursor >= maxVis)
                       ? (gameCursor - maxVis + 1) : 0;
        int endIdx = std::min((int)games.size(), startIdx + maxVis);

        int rowY = 30;
        for (int i = startIdx; i < endIdx; ++i) {
            bool isSel = (i == gameCursor);
            if (isSel) {
                Color bg = (confirmDelete && isSel)
                           ? COL_WARN_BG : COL_SEL_BG;
                drawRect(fb, 8, rowY - 1, 384, 26, bg);
                drawMedText(fb, 10, rowY + 6, ">", COL_YELLOW);
            }

            drawSmallIcon(fb, 24, rowY,
                          games[i].smallIcon, games[i].hasIcon);

            if (isSearchMode) {
                std::string tag = "[" + games[i].slotName + "]";
                Color tagCol = (games[i].slotName == currentSlot)
                               ? COL_GREEN : COL_CYAN;
                drawMedText(fb, 54, rowY + 6, games[i].displayName,
                            isSel ? COL_YELLOW : COL_WHITE, 304);
                drawMedText(fb, 308, rowY + 6, tag, tagCol, 390);
            } else {
                const std::string& lbl =
                    (isActiveSlot && sortMode == SORT_TID)
                    ? games[i].fullTitleId : games[i].displayName;
                drawMedText(fb, 54, rowY + 6, lbl,
                            isSel ? COL_YELLOW : COL_WHITE, 388);
            }
            rowY += 27;
        }
    }

    drawRect(fb, 8, 195, 384, 1, COL_GRAY);

    if (confirmDelete && !games.empty()) {
        std::string extra;
        std::string medText = tr().delBaseHelp;
        if (games[gameCursor].hasUpdate) {
            extra += "+U";
            medText += " [L]U";
        }
        if (games[gameCursor].hasDlc) {
            extra += " +D";
            medText += " [R]D";
        }
        if (games[gameCursor].hasLuma) {
            extra += " +Luma";
            medText += " [SEL]Luma";
        }
        medText += (g_lang == LANG_ZH) ? " [B]取消" : " [B]Cancel";

        int extraX = games[gameCursor].hasLuma ? 260 : 326;
        int subMaxX = extra.empty() ? 388 : (extraX - 6);
        drawMedText(fb, 10, 201,
                    "ID:" + games[gameCursor].fullTitleId,
                    COL_YELLOW, subMaxX);
        if (!extra.empty()) {
            drawMedText(fb, extraX, 201, extra, COL_YELLOW, 390);
        }
        drawMedText(fb, 10, 221, medText, COL_RED, 390);
    } else {
        if (!games.empty()) {
            std::string extra;
            if (games[gameCursor].hasUpdate) extra += "+U";
            if (games[gameCursor].hasDlc)    extra += " +D";
            if (games[gameCursor].hasLuma)   extra += " +Luma";

            std::string subInfo;
            if (isActiveSlot && !isSearchMode &&
                sortMode == SORT_TID) {
                subInfo = tr().namePrefix +
                          games[gameCursor].displayName;
            } else {
                subInfo = "ID:" + games[gameCursor].fullTitleId;
            }

            int extraX = games[gameCursor].hasLuma ? 260 : 326;
            int subMaxX = extra.empty() ? 388 : (extraX - 6);
            drawMedText(fb, 10, 201, subInfo, COL_GRAY, subMaxX);
            if (!extra.empty()) {
                drawMedText(fb, extraX, 201, extra, COL_YELLOW, 390);
            }
        }

        if (!statusMsg.empty()) {
            drawMedText(fb, 10, 221, statusMsg, COL_GREEN, 390);
        } else if (isSearchMode) {
            bool isAct = (!games.empty() &&
                          games[gameCursor].slotName == currentSlot);
            drawMedText(fb, 10, 221,
                        isAct ? tr().runHelp : tr().locateHelp,
                        COL_WHITE, 390);
        } else if (isActiveSlot) {
            drawMedText(fb, 10, 221, tr().actListHelp,
                        COL_WHITE, 390);
        } else {
            drawMedText(fb, 10, 221, tr().inactListHelp,
                        COL_WHITE, 390);
        }
    }

    gfxFlushBuffers();
    gfxSwapBuffers();
}
//14
enum AppScreen {
    SCREEN_SLOTS,
    SCREEN_GAMES,
    SCREEN_SEARCH
};

int main(int argc, char* argv[]) {
    gfxInitDefault();
    gfxSetDoubleBuffering(GFX_TOP, true);

    g_hasSysFont = R_SUCCEEDED(fontEnsureMapped());
    Result nsRes = nsInit();
    Result amRes = amInit();
    if (R_SUCCEEDED(amRes)) {
        processAutoTemplateSetup();
    }

    std::string currentSlot = readCurrentSlot();
    ensureDir(BANK_ROOT);
    std::string statusMsg = "";

    std::vector<SlotItem> slots = getSlots(currentSlot);
    int slotCursor = 0;

    for (size_t i = 0; i < slots.size(); ++i) {
        if (slots[i].folderName == currentSlot) {
            slotCursor = (int)i;
            break;
        }
    }

    AppScreen screen = SCREEN_SLOTS;
    std::string gameStatusMsg = "";
    std::string inspectSlot = "";
    std::string searchKeyword = "";
    std::vector<GameItem> slotGames;
    int gameCursor = 0;
    SortMode activeSortMode = SORT_RECENT;
    bool confirmDelete = false;
    char msgBuf[128];

    renderMainUI(slots, slotCursor, currentSlot, statusMsg);

    while (aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();

        if (kDown & KEY_START) break;

        if (screen == SCREEN_SLOTS) {
            if (kDown & KEY_UP) {
                slotCursor = (slotCursor - 1 + (int)slots.size())
                             % (int)slots.size();
                statusMsg.clear();
                renderMainUI(slots, slotCursor,
                             currentSlot, statusMsg);
            } else if (kDown & KEY_DOWN) {
                slotCursor = (slotCursor + 1) % (int)slots.size();
                statusMsg.clear();
                renderMainUI(slots, slotCursor,
                             currentSlot, statusMsg);
            } else if (kDown & KEY_L) {
                g_lang = (g_lang == LANG_ZH) ? LANG_EN : LANG_ZH;
                writeCurrentSlot(currentSlot);
                statusMsg = (g_lang == LANG_ZH)
                    ? "界面语言已切换为简体中文"
                    : "Language switched to English";
                renderMainUI(slots, slotCursor,
                             currentSlot, statusMsg);
            } else if (kDown & KEY_Y) {
                int nextNum = 1;
                while (true) {
                    std::string cand =
                        "Slot" + std::to_string(nextNum);
                    bool existsInList = false;
                    for (const auto& item : slots) {
                        if (item.folderName == cand) {
                            existsInList = true;
                            break;
                        }
                    }
                    if (!existsInList) {
                        SlotItem newItem;
                        newItem.folderName = cand;
                        newItem.exists = false;
                        newItem.hasIcon = false;
                        memset(newItem.iconPixels, 0,
                               sizeof(newItem.iconPixels));
                        slots.push_back(newItem);
                        slotCursor = (int)slots.size() - 1;
                        snprintf(msgBuf, sizeof(msgBuf),
                                 tr().addedSlotFmt, cand.c_str());
                        statusMsg = msgBuf;
                        break;
                    }
                    nextNum++;
                }
                renderMainUI(slots, slotCursor,
                             currentSlot, statusMsg);
            } else if (kDown & KEY_X) {
                inspectSlot = slots[slotCursor].folderName;
                snprintf(msgBuf, sizeof(msgBuf),
                         tr().loadSlotFmt, inspectSlot.c_str());
                statusMsg = msgBuf;
                renderMainUI(slots, slotCursor,
                             currentSlot, statusMsg);
                gspWaitForVBlank();

                slotGames = scanSlotGames(inspectSlot, currentSlot);
                gameCursor = 0;
                activeSortMode = SORT_RECENT;
                confirmDelete = false;
                statusMsg.clear();
                gameStatusMsg.clear();
                screen = SCREEN_GAMES;
                renderGamesUI(inspectSlot, slotGames, gameCursor,
                              false, inspectSlot == currentSlot,
                              currentSlot, activeSortMode,
                              confirmDelete, gameStatusMsg);
            } else if (kDown & KEY_SELECT) {
                if (promptSearchKeyword(searchKeyword)) {
                    statusMsg = tr().searchAllMsg;
                    renderMainUI(slots, slotCursor,
                                 currentSlot, statusMsg);
                    gspWaitForVBlank();

                    slotGames = searchAllSlotsGames(
                        slots, currentSlot, searchKeyword);
                    gameCursor = 0;
                    confirmDelete = false;
                    statusMsg.clear();
                    gameStatusMsg.clear();
                    screen = SCREEN_SEARCH;
                    std::string title = searchKeyword.empty()
                        ? tr().allGamesTitle
                        : (tr().findPrefix + searchKeyword);
                    renderGamesUI(title, slotGames, gameCursor,
                                  true, false, currentSlot,
                                  SORT_NAME, false, gameStatusMsg);
                } else {
                    renderMainUI(slots, slotCursor,
                                 currentSlot, statusMsg);
                }
            } else if (kDown & KEY_A) {
                std::string target = slots[slotCursor].folderName;
                if (switchSlot(currentSlot, target, statusMsg)) {
                    u8* fb = gfxGetFramebuffer(
                        GFX_TOP, GFX_LEFT, nullptr, nullptr);
                    clearScreen(fb, COL_BG);
                    snprintf(msgBuf, sizeof(msgBuf),
                             tr().switchOkFmt, target.c_str());
                    drawMedText(fb, 24, 90, msgBuf, COL_GREEN);
                    drawMedText(fb, 24, 120,
                                tr().rebootMsg, COL_WHITE);
                    gfxFlushBuffers();
                    gfxSwapBuffers();
                    svcSleepThread(500000000ULL);
                    if (R_SUCCEEDED(nsRes)) NS_RebootSystem();
                    else APT_HardwareResetAsync();
                    break;
                } else {
                    renderMainUI(slots, slotCursor,
                                 currentSlot, statusMsg);
                }
            } else if ((kDown & KEY_R) &&
                       slots[slotCursor].folderName == currentSlot) {
                statusMsg = tr().fetchIconMsg;
                renderMainUI(slots, slotCursor,
                             currentSlot, statusMsg);
                gspWaitForVBlank();

                copyActiveAnemoneIconToSlot(
                    slots[slotCursor], currentSlot, statusMsg);
                renderMainUI(slots, slotCursor,
                             currentSlot, statusMsg);
            }
        } else if (screen == SCREEN_GAMES) {
            bool isAct = (inspectSlot == currentSlot);

            if (confirmDelete && isAct && !slotGames.empty()) {
                u32 validKeys = KEY_X | KEY_Y | KEY_A;
                if (slotGames[gameCursor].hasUpdate)
                    validKeys |= KEY_L;
                if (slotGames[gameCursor].hasDlc)
                    validKeys |= KEY_R;
                if (slotGames[gameCursor].hasLuma)
                    validKeys |= KEY_SELECT;

                if (kDown & validKeys) {
                    int delMode = 0;
                    if (kDown & KEY_Y) delMode = 1;
                    else if (kDown & KEY_A) delMode = 2;
                    else if (kDown & KEY_L) delMode = 3;
                    else if (kDown & KEY_R) delMode = 4;
                    else if (kDown & KEY_SELECT) delMode = 5;

                    confirmDelete = false;
                    gameStatusMsg = tr().deletingMsg;
                    renderGamesUI(inspectSlot, slotGames, gameCursor,
                                  false, isAct, currentSlot,
                                  activeSortMode, confirmDelete,
                                  gameStatusMsg);
                    gspWaitForVBlank();

                    if (deleteTitleOptions(
                            slotGames[gameCursor].titleId,
                            delMode, gameStatusMsg)) {
                        if (delMode <= 2) {
                            slotGames.erase(
                                slotGames.begin() + gameCursor);
                            if (gameCursor >= (int)slotGames.size() &&
                                gameCursor > 0) gameCursor--;
                        } else if (delMode == 3) {
                            slotGames[gameCursor].hasUpdate = false;
                        } else if (delMode == 4) {
                            slotGames[gameCursor].hasDlc = false;
                        } else if (delMode == 5) {
                            slotGames[gameCursor].hasLuma = false;
                        }
                    }
                    renderGamesUI(inspectSlot, slotGames, gameCursor,
                                  false, isAct, currentSlot,
                                  activeSortMode, confirmDelete,
                                  gameStatusMsg);
                } else if (kDown & KEY_B) {
                    confirmDelete = false;
                    gameStatusMsg = tr().delCanceled;
                    renderGamesUI(inspectSlot, slotGames, gameCursor,
                                  false, isAct, currentSlot,
                                  activeSortMode, confirmDelete,
                                  gameStatusMsg);
                }
            } else {
//15
                if (kDown & KEY_B) {
                    statusMsg.clear();
                    gameStatusMsg.clear();
                    confirmDelete = false;
                    screen = SCREEN_SLOTS;
                    renderMainUI(slots, slotCursor,
                                 currentSlot, statusMsg);
                } else if ((kDown & KEY_UP) && !slotGames.empty()) {
                    gameCursor = (gameCursor - 1 +
                                  (int)slotGames.size())
                                 % (int)slotGames.size();
                    gameStatusMsg.clear();
                    renderGamesUI(inspectSlot, slotGames, gameCursor,
                                  false, isAct, currentSlot,
                                  activeSortMode, confirmDelete,
                                  gameStatusMsg);
                } else if ((kDown & KEY_DOWN) && !slotGames.empty()) {
                    gameCursor = (gameCursor + 1) %
                                 (int)slotGames.size();
                    gameStatusMsg.clear();
                    renderGamesUI(inspectSlot, slotGames, gameCursor,
                                  false, isAct, currentSlot,
                                  activeSortMode, confirmDelete,
                                  gameStatusMsg);
                } else if ((kDown & KEY_LEFT) && !slotGames.empty()) {
                    gameCursor = std::max(0, gameCursor - 6);
                    gameStatusMsg.clear();
                    renderGamesUI(inspectSlot, slotGames, gameCursor,
                                  false, isAct, currentSlot,
                                  activeSortMode, confirmDelete,
                                  gameStatusMsg);
                } else if ((kDown & KEY_RIGHT) && !slotGames.empty()) {
                    gameCursor = std::min(
                        (int)slotGames.size() - 1, gameCursor + 6);
                    gameStatusMsg.clear();
                    renderGamesUI(inspectSlot, slotGames, gameCursor,
                                  false, isAct, currentSlot,
                                  activeSortMode, confirmDelete,
                                  gameStatusMsg);
                } else if (isAct && (kDown & KEY_L) &&
                           !slotGames.empty()) {
                    activeSortMode =
                        (SortMode)(((int)activeSortMode + 1) % 4);
                    sortGameItems(slotGames, activeSortMode);
                    gameCursor = 0;
                    gameStatusMsg = tr().sortMsgs[(int)activeSortMode];
                    renderGamesUI(inspectSlot, slotGames, gameCursor,
                                  false, isAct, currentSlot,
                                  activeSortMode, confirmDelete,
                                  gameStatusMsg);
                } else if (isAct && (kDown & KEY_A) &&
                           !slotGames.empty()) {
                    gameStatusMsg = tr().launchingMsg;
                    renderGamesUI(inspectSlot, slotGames, gameCursor,
                                  false, isAct, currentSlot,
                                  activeSortMode, confirmDelete,
                                  gameStatusMsg);
                    gspWaitForVBlank();

                    if (R_SUCCEEDED(amRes)) { amExit(); amRes = -1; }
                    if (R_SUCCEEDED(nsRes)) { nsExit(); nsRes = -1; }

                    if (launchTitle(slotGames[gameCursor].titleId,
                                    gameStatusMsg)) {
                        while (aptMainLoop()) gspWaitForVBlank();
                        break;
                    } else {
                        amRes = amInit();
                        nsRes = nsInit();
                        renderGamesUI(inspectSlot, slotGames,
                                      gameCursor, false, isAct,
                                      currentSlot, activeSortMode,
                                      confirmDelete, gameStatusMsg);
                    }
                } else if (isAct && (kDown & KEY_X) &&
                           !slotGames.empty()) {
                    if (!slotGames[gameCursor].lumaChecked) {
                        slotGames[gameCursor].hasLuma =
                            lumaTitleDirHasOtherEntries(
                                slotGames[gameCursor].fullTitleId);
                        slotGames[gameCursor].lumaChecked = true;
                    }
                    confirmDelete = true;
                    gameStatusMsg.clear();
                    renderGamesUI(inspectSlot, slotGames, gameCursor,
                                  false, isAct, currentSlot,
                                  activeSortMode, confirmDelete,
                                  gameStatusMsg);
                }
            }
        } else if (screen == SCREEN_SEARCH) {
            std::string title = searchKeyword.empty()
                ? tr().allGamesTitle
                : (tr().findPrefix + searchKeyword);
            if (kDown & KEY_B) {
                statusMsg.clear();
                gameStatusMsg.clear();
                screen = SCREEN_SLOTS;
                renderMainUI(slots, slotCursor,
                             currentSlot, statusMsg);
            } else if (kDown & KEY_SELECT) {
                if (promptSearchKeyword(searchKeyword)) {
                    gameStatusMsg = tr().searchAllMsg;
                    renderGamesUI(title, slotGames, gameCursor,
                                  true, false, currentSlot,
                                  SORT_NAME, false, gameStatusMsg);
                    gspWaitForVBlank();
                    slotGames = searchAllSlotsGames(
                        slots, currentSlot, searchKeyword);
                    gameCursor = 0;
                    title = searchKeyword.empty()
                        ? tr().allGamesTitle
                        : (tr().findPrefix + searchKeyword);
                }
                gameStatusMsg.clear();
                renderGamesUI(title, slotGames, gameCursor,
                              true, false, currentSlot,
                              SORT_NAME, false, gameStatusMsg);
            } else if ((kDown & KEY_UP) && !slotGames.empty()) {
                gameCursor = (gameCursor - 1 + (int)slotGames.size())
                             % (int)slotGames.size();
                gameStatusMsg.clear();
                renderGamesUI(title, slotGames, gameCursor,
                              true, false, currentSlot,
                              SORT_NAME, false, gameStatusMsg);
            } else if ((kDown & KEY_DOWN) && !slotGames.empty()) {
                gameCursor = (gameCursor + 1) % (int)slotGames.size();
                gameStatusMsg.clear();
                renderGamesUI(title, slotGames, gameCursor,
                              true, false, currentSlot,
                              SORT_NAME, false, gameStatusMsg);
            } else if ((kDown & KEY_LEFT) && !slotGames.empty()) {
                gameCursor = std::max(0, gameCursor - 6);
                gameStatusMsg.clear();
                renderGamesUI(title, slotGames, gameCursor,
                              true, false, currentSlot,
                              SORT_NAME, false, gameStatusMsg);
            } else if ((kDown & KEY_RIGHT) && !slotGames.empty()) {
                gameCursor = std::min(
                    (int)slotGames.size() - 1, gameCursor + 6);
                gameStatusMsg.clear();
                renderGamesUI(title, slotGames, gameCursor,
                              true, false, currentSlot,
                              SORT_NAME, false, gameStatusMsg);
            } else if ((kDown & KEY_A) && !slotGames.empty()) {
                std::string foundSlot = slotGames[gameCursor].slotName;
                if (foundSlot == currentSlot) {
                    gameStatusMsg = tr().launchingMsg;
                    renderGamesUI(title, slotGames, gameCursor,
                                  true, false, currentSlot,
                                  SORT_NAME, false, gameStatusMsg);
                    gspWaitForVBlank();

                    if (R_SUCCEEDED(amRes)) { amExit(); amRes = -1; }
                    if (R_SUCCEEDED(nsRes)) { nsExit(); nsRes = -1; }

                    if (launchTitle(slotGames[gameCursor].titleId,
                                    gameStatusMsg)) {
                        while (aptMainLoop()) gspWaitForVBlank();
                        break;
                    } else {
                        amRes = amInit();
                        nsRes = nsInit();
                        renderGamesUI(title, slotGames, gameCursor,
                                      true, false, currentSlot,
                                      SORT_NAME, false, gameStatusMsg);
                    }
                } else {
                    for (size_t i = 0; i < slots.size(); ++i) {
                        if (slots[i].folderName == foundSlot) {
                            slotCursor = (int)i;
                            break;
                        }
                    }
                    snprintf(msgBuf, sizeof(msgBuf),
                             tr().locatedFmt, foundSlot.c_str());
                    statusMsg = msgBuf;
                    gameStatusMsg.clear();
                    screen = SCREEN_SLOTS;
                    renderMainUI(slots, slotCursor,
                                 currentSlot, statusMsg);
                }
            }
        }
        gspWaitForVBlank();
    }

    if (R_SUCCEEDED(amRes)) amExit();
    if (R_SUCCEEDED(nsRes)) nsExit();
    gfxExit();
    return 0;
}

