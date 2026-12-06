// 產生 kortlinje_c6/FontCJK.h：8×8 繁體中文點陣字庫。
//
// 來源：Fusion Pixel Font 8px（zh_tw 字形，SIL OFL 1.1，https://github.com/TakWolf/fusion-pixel-font）
// 收錄範圍：Big5 全部漢字（常用 5,401 + 次常用 7,652）、Big5 符號、全形標點、假名、注音。
//
// 用法：
//   1. 下載 fusion-pixel-font-8px-monospaced-bdf-*.zip 並解壓縮
//   2. node tools/gen_cjk_font.js <fusion-pixel-8px-monospaced-zh_tw.bdf> kortlinje_c6/FontCJK.h
//
// 輸出格式：CODES[] 是由小到大排序的 Unicode 碼位（供二分搜尋），
//           BITMAPS[i] 是 8 欄，每欄 1 byte，bit0 在最上面（和 Font9x6 同方向）。
const fs = require("fs");

const [, , bdfPath, outPath] = process.argv;
if (!bdfPath || !outPath) {
  console.error("用法：node gen_cjk_font.js <font.bdf> <FontCJK.h>");
  process.exit(1);
}

// ── 1. 讀 BDF ──
const glyphs = new Map();  // codepoint → Uint8Array(8) 欄資料
{
  const lines = fs.readFileSync(bdfPath, "utf8").split(/\r?\n/);
  let enc = -1, bbx = null, rows = null;
  for (const line of lines) {
    if (line.startsWith("ENCODING ")) enc = parseInt(line.slice(9), 10);
    else if (line.startsWith("BBX ")) bbx = line.slice(4).trim().split(/\s+/).map(Number);
    else if (line === "BITMAP") rows = [];
    else if (line === "ENDCHAR") {
      if (enc >= 0 && enc < 0x10000 && bbx && rows) {
        const [w, h, xoff, yoff] = bbx;
        const cols = new Uint8Array(8);
        // 8×8 格子：最上面一列的 y（以基線為 0）是 6，最下面是 -1
        const top = 6 - (yoff + h - 1);
        rows.forEach((hex, i) => {
          const bits = parseInt(hex, 16);
          const width = hex.length * 4;
          for (let x = 0; x < w; ++x) {
            if (!((bits >> (width - 1 - x)) & 1)) continue;
            const cx = xoff + x, cy = top + i;
            if (cx >= 0 && cx < 8 && cy >= 0 && cy < 8) cols[cx] |= 1 << cy;
          }
        });
        glyphs.set(enc, cols);
      }
      enc = -1; bbx = null; rows = null;
    } else if (rows && /^[0-9A-Fa-f]+$/.test(line)) rows.push(line);
  }
}
console.error(`BDF 共 ${glyphs.size} 個字形`);

// ── 2. 決定收錄的碼位 ──
const want = new Set();
const big5 = new TextDecoder("big5");
for (let lead = 0xa1; lead <= 0xf9; ++lead) {
  for (let trail = 0x40; trail <= 0xfe; ++trail) {
    if (trail > 0x7e && trail < 0xa1) continue;
    const s = big5.decode(Uint8Array.of(lead, trail));
    if (s.length !== 1 || s === " ") continue;
    const cp = s.codePointAt(0);
    if (cp < 0x80 || cp >= 0xe000) continue;  // 排除私有區與相容區以外的怪值
    want.add(cp);
  }
}
const addRange = (a, b) => { for (let c = a; c <= b; ++c) want.add(c); };
addRange(0x2000, 0x206f);  // 一般標點
addRange(0x3000, 0x303f);  // CJK 標點
addRange(0x3040, 0x30ff);  // 平假名、片假名
addRange(0x3100, 0x312f);  // 注音
addRange(0xff01, 0xff5e);  // 全形 ASCII
addRange(0xffe0, 0xffe5);

const list = [...want].filter((c) => glyphs.has(c) && glyphs.get(c).some((b) => b)).sort((a, b) => a - b);
const hanzi = list.filter((c) => c >= 0x4e00 && c <= 0x9fff).length;
console.error(`收錄 ${list.length} 字（其中漢字 ${hanzi}）；缺字 ${want.size - list.length}`);

// ── 3. 輸出 ──
const hex2 = (n) => "0x" + n.toString(16).padStart(2, "0");
const out = [];
out.push("#pragma once");
out.push("// 自動產生，請勿手動修改：node tools/gen_cjk_font.js <font.bdf> kortlinje_c6/FontCJK.h");
out.push("// 8×8 繁體中文點陣字庫，字形來自 Fusion Pixel Font 8px（SIL OFL 1.1，© TakWolf）。");
out.push(`// 收錄 ${list.length} 字，約 ${Math.round((list.length * 10) / 1024)} KB。`);
out.push("#include <Arduino.h>");
out.push("");
out.push("namespace FontCJK {");
out.push(`constexpr uint16_t COUNT = ${list.length};`);
out.push("const uint16_t CODES[COUNT] PROGMEM = {");
for (let i = 0; i < list.length; i += 16) out.push("  " + list.slice(i, i + 16).map((c) => "0x" + c.toString(16)).join(",") + ",");
out.push("};");
out.push("const uint8_t BITMAPS[COUNT][8] PROGMEM = {");
for (let i = 0; i < list.length; ++i) {
  const g = glyphs.get(list[i]);
  out.push("{" + Array.from(g, hex2).join(",") + "},");
}
out.push("};");
out.push("}  // namespace FontCJK");
fs.writeFileSync(outPath, out.join("\n") + "\n");
