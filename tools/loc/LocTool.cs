// LocTool - Doom II RPG (iOS) string/font localisation helper.
// Compile with the .NET Framework 4.0 csc (C# 5).
//
//   LocTool extract <ipa> <outDir>
//   LocTool build   <inDir> <outDir>
//   LocTool verify  <ipa> <builtDir>
//   LocTool font    <srcBmp> <outBmp> [fontName] [emPx] [bold] [outlinePx]

using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Drawing.Text;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Text;

internal static class LocTool
{
    // ---------------------------------------------------------------- model

    private sealed class Rec
    {
        public int Chunk;
        public int Offset;
        public int Size;
    }

    private const int MAXTEXT = 15;
    private const int STR_BASE = 0xBC;   // first Cyrillic byte
    private const int STR_CELL = 144;    // first Cyrillic glyph cell

    // 68 characters: 32 upper, 32 lower, Yo/yo, guillemets.
    private const string Cyrillic =
        "АБВГДЕЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ" +
        "абвгдежзийклмнопрстуфхцчшщъыьэюя" +
        "Ёё«»";

    private static readonly string[] ChunkNames = { "strings00.bin", "strings01.bin", "strings02.bin" };

    // ------------------------------------------------------------- utilities

    private static byte[] ReadAll(string path)
    {
        return File.ReadAllBytes(path);
    }

    private static void WriteAll(string path, byte[] data)
    {
        string dir = Path.GetDirectoryName(path);
        if (!string.IsNullOrEmpty(dir)) Directory.CreateDirectory(dir);
        File.WriteAllBytes(path, data);
    }

    private static int I32(byte[] b, int o)
    {
        return b[o] | (b[o + 1] << 8) | (b[o + 2] << 16) | (b[o + 3] << 24);
    }

    private static int U16(byte[] b, int o)
    {
        return b[o] | (b[o + 1] << 8);
    }

    private static void P32(byte[] b, int o, int v)
    {
        b[o] = (byte)(v & 0xFF);
        b[o + 1] = (byte)((v >> 8) & 0xFF);
        b[o + 2] = (byte)((v >> 16) & 0xFF);
        b[o + 3] = (byte)((v >> 24) & 0xFF);
    }

    private static void P16(byte[] b, int o, int v)
    {
        b[o] = (byte)(v & 0xFF);
        b[o + 1] = (byte)((v >> 8) & 0xFF);
    }

    // ------------------------------------------------------------ zip access

    private static byte[] ZipEntry(string zipPath, string suffix)
    {
        using (ZipArchive zip = ZipFile.OpenRead(zipPath))
        {
            foreach (ZipArchiveEntry e in zip.Entries)
            {
                if (e.FullName.EndsWith(suffix, StringComparison.OrdinalIgnoreCase))
                {
                    using (Stream s = e.Open())
                    using (MemoryStream m = new MemoryStream())
                    {
                        s.CopyTo(m);
                        return m.ToArray();
                    }
                }
            }
        }
        throw new Exception("Entry not found in archive: " + suffix);
    }

    // ---------------------------------------------------------- idx parsing

    private static List<Rec> ParseIdx(byte[] idx)
    {
        int count = U16(idx, 0);
        List<Rec> recs = new List<Rec>();
        int pos = 2;
        Rec last = null;
        while (recs.Count < count && pos + 5 <= idx.Length)
        {
            int chunk = idx[pos];
            int off = I32(idx, pos + 1);
            pos += 5;

            if (chunk == 0xFF)
            {
                if (last != null) last.Size = off - last.Offset;
                last = null;
                continue;
            }

            if (last != null && last.Chunk == chunk) last.Size = off - last.Offset;

            Rec r = new Rec();
            r.Chunk = chunk;
            r.Offset = off;
            recs.Add(r);
            last = r;
        }
        return recs;
    }

    private static List<string> SplitStrings(byte[] data, Rec r)
    {
        List<string> list = new List<string>();
        int end = r.Offset + r.Size;
        int start = r.Offset;
        for (int i = r.Offset; i < end; i++)
        {
            if (data[i] == 0)
            {
                list.Add(EncodeLine(data, start, i));
                start = i + 1;
            }
        }
        return list;
    }

    private static string EncodeLine(byte[] data, int start, int end)
    {
        StringBuilder sb = new StringBuilder();
        for (int i = start; i < end; i++)
        {
            int v = data[i];
            if (v == '{')
            {
                sb.Append("{{");
            }
            else if (v >= 0x20 && v < 0x7F)
            {
                sb.Append((char)v);
            }
            else
            {
                sb.Append('{');
                sb.Append(v.ToString("X2", CultureInfo.InvariantCulture));
                sb.Append('}');
            }
        }
        return sb.ToString();
    }

    private static List<string> SplitStringsDecoded(byte[] data, Rec r)
    {
        List<string> list = new List<string>();
        int end = r.Offset + r.Size;
        int start = r.Offset;
        for (int i = r.Offset; i < end; i++)
        {
            if (data[i] == 0)
            {
                list.Add(DecodeLine(data, start, i));
                start = i + 1;
            }
        }
        return list;
    }

    private static string DecodeLine(byte[] data, int start, int end)
    {
        StringBuilder sb = new StringBuilder();
        for (int i = start; i < end; i++)
        {
            int v = data[i];
            if (v >= 0x20 && v < 0x7F) sb.Append((char)v);
            else if (v == 0x80) sb.Append('\u2014');
            else if (v == 0x85) sb.Append('\u2026');
            else if (v >= STR_BASE && v <= 0xFF)
            {
                int ci = v - STR_BASE;
                sb.Append(ci < Cyrillic.Length ? Cyrillic[ci] : '?');
            }
            else sb.Append('{').Append(v.ToString("X2", CultureInfo.InvariantCulture)).Append('}');
        }
        return sb.ToString();
    }

    // -------------------------------------------------------------- extract

    private static int Extract(string ipa, string outDir)
    {
        byte[] idx = ZipEntry(ipa, "/strings.idx");
        List<Rec> recs = ParseIdx(idx);
        if (recs.Count != MAXTEXT) throw new Exception("Expected 15 tables, got " + recs.Count);

        byte[][] chunks = new byte[3][];
        for (int i = 0; i < 3; i++) chunks[i] = ZipEntry(ipa, "/" + ChunkNames[i]);

        Directory.CreateDirectory(outDir);
        StringBuilder meta = new StringBuilder();
        meta.AppendLine("tables=" + recs.Count);

        for (int t = 0; t < MAXTEXT; t++)
        {
            Rec r = recs[t];
            List<string> strings = SplitStrings(chunks[r.Chunk], r);
            meta.AppendLine("T" + t + "=" + strings.Count);

            StringBuilder text = new StringBuilder();
            for (int i = 0; i < strings.Count; i++)
            {
                text.Append(strings[i]);
                text.Append('\n');
            }
            WriteAll(Path.Combine(outDir, "T" + t + ".txt"),
                     new UTF8Encoding(false).GetBytes(text.ToString()));

            Console.WriteLine("T{0,-2} chunk={1} off={2,6} size={3,6} strings={4}",
                              t, r.Chunk, r.Offset, r.Size, strings.Count);
        }

        WriteAll(Path.Combine(outDir, "meta.txt"),
                 new UTF8Encoding(false).GetBytes(meta.ToString()));
        return 0;
    }

    // ---------------------------------------------------------------- build

    private static Dictionary<string, string> ReadMeta(string dir)
    {
        Dictionary<string, string> map = new Dictionary<string, string>();
        foreach (string line in File.ReadAllLines(Path.Combine(dir, "meta.txt")))
        {
            int eq = line.IndexOf('=');
            if (eq > 0) map[line.Substring(0, eq).Trim()] = line.Substring(eq + 1).Trim();
        }
        return map;
    }

    private static List<string> ReadTable(string path, int expected)
    {
        string all = File.ReadAllText(path, new UTF8Encoding(false));
        string[] parts = all.Split('\n');
        List<string> lines = new List<string>();
        for (int i = 0; i < parts.Length; i++)
        {
            string s = parts[i];
            if (s.EndsWith("\r")) s = s.Substring(0, s.Length - 1);
            lines.Add(s);
        }
        // A trailing newline produces one empty extra element.
        if (lines.Count > 0 && lines[lines.Count - 1].Length == 0 && lines.Count > expected)
            lines.RemoveAt(lines.Count - 1);

        if (lines.Count != expected)
            throw new Exception(path + ": expected " + expected + " strings, found " + lines.Count);
        return lines;
    }

    private static int CyrillicIndex(char c)
    {
        return Cyrillic.IndexOf(c);
    }

    private static void EncodeString(string s, string where, List<byte> outBytes)
    {
        for (int i = 0; i < s.Length; i++)
        {
            char c = s[i];

            if (c == '{')
            {
                if (i + 1 < s.Length && s[i + 1] == '{')
                {
                    outBytes.Add((byte)'{');
                    i++;
                    continue;
                }
                if (i + 3 < s.Length && s[i + 3] == '}' &&
                    IsHex(s[i + 1]) && IsHex(s[i + 2]))
                {
                    outBytes.Add((byte)int.Parse(s.Substring(i + 1, 2), NumberStyles.HexNumber));
                    i += 3;
                    continue;
                }
                throw new Exception(where + ": stray '{'");
            }

            if (c >= 0x20 && c < 0x7F)
            {
                outBytes.Add((byte)c);
                continue;
            }

            int ci = CyrillicIndex(c);
            if (ci >= 0)
            {
                outBytes.Add((byte)(STR_BASE + ci));
                continue;
            }

            switch (c)
            {
                case '\u2014': // em dash
                case '\u2013': // en dash
                    outBytes.Add(0x80);
                    continue;
                case '\u2026': // ellipsis
                    outBytes.Add(0x85);
                    continue;
                case '\u00A0': // nbsp
                case '\t':
                    outBytes.Add((byte)' ');
                    continue;
                case '\u2116': // numero
                    outBytes.Add((byte)'N');
                    continue;
                case '\u2018':
                case '\u2019':
                    outBytes.Add((byte)'\'');
                    continue;
                case '\u201C':
                case '\u201D':
                    outBytes.Add((byte)'"');
                    continue;
            }

            throw new Exception(where + ": unsupported character U+" + ((int)c).ToString("X4") + " '" + c + "'");
        }
    }

    private static bool IsHex(char c)
    {
        return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
    }

    private static int Build(string inDir, string outDir)
    {
        Dictionary<string, string> meta = ReadMeta(inDir);
        if (!meta.ContainsKey("tables")) throw new Exception("meta.txt missing tables=");
        int tables = int.Parse(meta["tables"], CultureInfo.InvariantCulture);
        if (tables != MAXTEXT) throw new Exception("Unsupported table count " + tables);

        int[] counts = new int[MAXTEXT];
        for (int t = 0; t < MAXTEXT; t++)
        {
            string key = "T" + t;
            if (!meta.ContainsKey(key)) throw new Exception("meta.txt missing " + key);
            counts[t] = int.Parse(meta[key], CultureInfo.InvariantCulture);
        }

        byte[][] chunkData = new byte[3][];
        for (int c = 0; c < 3; c++) chunkData[c] = new byte[0];
        List<Rec> recs = new List<Rec>();

        for (int t = 0; t < MAXTEXT; t++)
        {
            int chunk = (t <= 4) ? 0 : (t <= 8 ? 1 : 2);
            List<string> lines = ReadTable(Path.Combine(inDir, "T" + t + ".txt"), counts[t]);

            List<byte> table = new List<byte>();
            for (int i = 0; i < lines.Count; i++)
            {
                EncodeString(lines[i], "T" + t + "[" + i + "]", table);
                table.Add(0);
            }

            Rec r = new Rec();
            r.Chunk = chunk;
            r.Offset = chunkData[chunk].Length;
            r.Size = table.Count;
            recs.Add(r);

            byte[] joined = new byte[chunkData[chunk].Length + table.Count];
            Buffer.BlockCopy(chunkData[chunk], 0, joined, 0, chunkData[chunk].Length);
            Buffer.BlockCopy(table.ToArray(), 0, joined, chunkData[chunk].Length, table.Count);
            chunkData[chunk] = joined;
        }

        // Build idx (2 + 15*5 + 3*5 = 92 bytes).
        List<byte> idx = new List<byte>();
        idx.Add((byte)(MAXTEXT & 0xFF));
        idx.Add((byte)(MAXTEXT >> 8));
        for (int t = 0; t < MAXTEXT; t++)
        {
            idx.Add((byte)recs[t].Chunk);
            byte[] off = BitConverter.GetBytes(recs[t].Offset);
            idx.Add(off[0]); idx.Add(off[1]); idx.Add(off[2]); idx.Add(off[3]);

            bool lastOfChunk = (t == 4 || t == 8 || t == 14);
            if (lastOfChunk)
            {
                int end = recs[t].Offset + recs[t].Size;
                idx.Add(0xFF);
                byte[] e = BitConverter.GetBytes(end);
                idx.Add(e[0]); idx.Add(e[1]); idx.Add(e[2]); idx.Add(e[3]);
            }
        }

        if (idx.Count != 92) throw new Exception("idx size " + idx.Count + " != 92");

        Directory.CreateDirectory(outDir);
        WriteAll(Path.Combine(outDir, "strings.idx"), idx.ToArray());
        for (int c = 0; c < 3; c++)
            WriteAll(Path.Combine(outDir, ChunkNames[c]), chunkData[c]);

        for (int t = 0; t < MAXTEXT; t++)
            Console.WriteLine("T{0,-2} strings={1,4} chunk={2} off={3,6} size={4,6}",
                              t, counts[t], recs[t].Chunk, recs[t].Offset, recs[t].Size);

        Console.WriteLine("idx=92  chunks={0}/{1}/{2}", chunkData[0].Length, chunkData[1].Length, chunkData[2].Length);
        return 0;
    }

    // --------------------------------------------------------------- verify

    private static int Verify(string ipa, string builtDir)
    {
        byte[] oIdx = ZipEntry(ipa, "/strings.idx");
        List<Rec> oRecs = ParseIdx(oIdx);
        byte[][] oChunks = new byte[3][];
        for (int i = 0; i < 3; i++) oChunks[i] = ZipEntry(ipa, "/" + ChunkNames[i]);

        byte[] bIdx = ReadAll(Path.Combine(builtDir, "strings.idx"));
        List<Rec> bRecs = ParseIdx(bIdx);

        int problems = 0;
        for (int t = 0; t < MAXTEXT; t++)
        {
            List<string> a = SplitStrings(oChunks[oRecs[t].Chunk], oRecs[t]);
            byte[] bc = ReadAll(Path.Combine(builtDir, ChunkNames[bRecs[t].Chunk]));
            List<string> b = SplitStrings(bc, bRecs[t]);
            if (a.Count != b.Count)
            {
                Console.WriteLine("T{0}: COUNT {1} != {2}", t, a.Count, b.Count);
                problems++;
            }
            for (int i = 0; i < Math.Min(a.Count, b.Count); i++)
            {
                if (a[i] != b[i])
                {
                    Console.WriteLine("T{0}[{1}]:\n  orig: {2}\n  new : {3}", t, i, a[i], b[i]);
                    problems++;
                    if (problems > 20) return 1;
                }
            }
        }
        Console.WriteLine(problems == 0 ? "VERIFY OK" : "VERIFY FAILED");
        return problems == 0 ? 0 : 1;
    }

    // ----------------------------------------------------------------- dump

    private static int Dump(string dir, int table)
    {
        byte[] idx = ReadAll(Path.Combine(dir, "strings.idx"));
        List<Rec> recs = ParseIdx(idx);
        if (table < 0 || table >= recs.Count) throw new Exception("Bad table " + table);
        Rec r = recs[table];
        byte[] chunk = ReadAll(Path.Combine(dir, ChunkNames[r.Chunk]));
        List<string> strings = SplitStringsDecoded(chunk, r);
        for (int i = 0; i < strings.Count; i++)
            Console.WriteLine("[" + i + "] " + strings[i]);
        return 0;
    }

    // ----------------------------------------------------------------- font

    private static readonly string[] FontChars = SplitCyrillic();

    private static string[] SplitCyrillic()
    {
        string[] a = new string[Cyrillic.Length];
        for (int i = 0; i < Cyrillic.Length; i++) a[i] = Cyrillic[i].ToString();
        return a;
    }

    private static int NearestGray(int[] grayIndex, int[] grayValue, int g)
    {
        int best = 0;
        int bestD = int.MaxValue;
        for (int i = 0; i < grayIndex.Length; i++)
        {
            int d = Math.Abs(grayValue[i] - g);
            if (d < bestD) { bestD = d; best = grayIndex[i]; }
        }
        return best;
    }

    private static float FontBaseline(FontFamily fam, FontStyle style, float em)
    {
        return fam.GetCellAscent(style) / (float)fam.GetEmHeight(style) * em;
    }

    private static byte[] RenderGlyph(string text, string fontName, float emPx, bool bold, float outlinePx,
                                      float scale, float baselinePx,
                                      int[] grayIndex, int[] grayValue)
    {
        const int CW = 12, CH = 16;
        const int S = 4;

        byte[] cell = new byte[CW * CH];

        using (Bitmap big = new Bitmap(CW * S, CH * S, PixelFormat.Format32bppArgb))
        {
            using (Graphics g = Graphics.FromImage(big))
            {
                g.Clear(Color.Transparent);
                g.SmoothingMode = SmoothingMode.AntiAlias;
                g.PixelOffsetMode = PixelOffsetMode.HighQuality;

                using (FontFamily fam = new FontFamily(fontName))
                using (GraphicsPath path = new GraphicsPath())
                {
                    FontStyle style = bold ? FontStyle.Bold : FontStyle.Regular;
                    StringFormat fmt = StringFormat.GenericTypographic;
                    fmt.FormatFlags |= StringFormatFlags.NoWrap | StringFormatFlags.NoClip;
                    path.AddString(text, fam, (int)style, emPx * S, PointF.Empty, fmt);

                    RectangleF b = path.GetBounds();
                    if (b.Width <= 0 || b.Height <= 0) return cell;

                    // One common scale and one common baseline for every glyph.
                    // This keeps Cyrillic on the same line as the Latin atlas.
                    float drawW = b.Width * scale;
                    float dx = (CW * S - drawW) / 2.0f - b.X * scale;
                    float dy = baselinePx * S - FontBaseline(fam, style, emPx * S) * scale;

                    g.TranslateTransform(dx, dy);
                    g.ScaleTransform(scale, scale);

                    if (outlinePx > 0)
                    {
                        using (Pen pen = new Pen(Color.Black, outlinePx * S))
                        {
                            pen.LineJoin = LineJoin.Round;
                            g.DrawPath(pen, path);
                        }
                    }
                    using (SolidBrush white = new SolidBrush(Color.White))
                        g.FillPath(white, path);
                }
            }

            // Downsample premultiplied colour.
            for (int oy = 0; oy < CH; oy++)
            {
                for (int ox = 0; ox < CW; ox++)
                {
                    long rSum = 0, aSum = 0;
                    for (int sy2 = 0; sy2 < S; sy2++)
                    {
                        for (int sx2 = 0; sx2 < S; sx2++)
                        {
                            Color c = big.GetPixel(ox * S + sx2, oy * S + sy2);
                            int a = c.A;
                            aSum += a;
                            rSum += (long)c.R * a / 255;
                        }
                    }
                    int n = S * S;
                    int alpha = (int)(aSum / n);
                    int gray = (int)(rSum / n);

                    if (alpha < 40) cell[oy * CW + ox] = 0;
                    else cell[oy * CW + ox] = (byte)NearestGray(grayIndex, grayValue, gray >= 128 ? 255 : 0);
                }
            }
        }
        return cell;
    }

    private struct FontMetrics
    {
        public float MaxWidth;
        public float AscH;
        public float DescH;
        public float CapH;
        public float XhH;
    }

    private static FontMetrics MeasureFont(string fontName, float emPx, bool bold)
    {
        const int S = 4;
        FontMetrics m = new FontMetrics();

        using (FontFamily fam = new FontFamily(fontName))
        {
            FontStyle style = bold ? FontStyle.Bold : FontStyle.Regular;
            float em = emPx * S;
            float baseline = FontBaseline(fam, style, em);
            float minY = 0.0f, maxBottom = 0.0f, maxWidth = 0.0f;
            float capTop = 0.0f, xhTop = 0.0f;

            StringFormat fmt = StringFormat.GenericTypographic;
            fmt.FormatFlags |= StringFormatFlags.NoWrap | StringFormatFlags.NoClip;

            for (int i = 0; i < FontChars.Length; i++)
            {
                using (GraphicsPath path = new GraphicsPath())
                {
                    path.AddString(FontChars[i], fam, (int)style, em, PointF.Empty, fmt);
                    RectangleF b = path.GetBounds();

                    if (b.Width > maxWidth) maxWidth = b.Width;
                    if (b.Y < minY) minY = b.Y;
                    if (b.Bottom > maxBottom) maxBottom = b.Bottom;
                    if (i == 0) capTop = b.Y;       // А
                    if (i == 32) xhTop = b.Y;       // а
                }
            }

            m.MaxWidth = maxWidth;
            m.AscH = baseline - minY;
            m.DescH = maxBottom - baseline;
            m.CapH = baseline - capTop;
            m.XhH = baseline - xhTop;
        }

        return m;
    }

    private static int Font(string srcBmp, string outBmp, string fontName, float emPx, bool bold, float outlinePx)
    {
        byte[] src = ReadAll(srcBmp);
        int offBits = I32(src, 10);
        int w = I32(src, 18);
        int h = I32(src, 22);
        int bpp = U16(src, 28);
        if (bpp != 8) throw new Exception("Expected 8bpp source, got " + bpp);
        int stride = ((w * bpp + 31) / 32) * 4;
        if (offBits + stride * h > src.Length) throw new Exception("Bad BMP size");

        int newH = 224; // 14 rows - 68 glyphs from cell 144
        int newOff = offBits;
        byte[] dst = new byte[newOff + stride * newH];
        Buffer.BlockCopy(src, 0, dst, 0, newOff);

        P32(dst, 2, dst.Length);
        P32(dst, 22, newH);
        P32(dst, 34, stride * newH);

        // Palette grey ramp.
        List<int> gi = new List<int>();
        List<int> gv = new List<int>();
        for (int i = 0; i < 256; i++)
        {
            int p = 54 + i * 4;
            if (p + 3 >= newOff) break;
            int b = dst[p], g = dst[p + 1], r = dst[p + 2];
            if (i >= 6 && Math.Abs(r - g) <= 2 && Math.Abs(g - b) <= 2)
            {
                gi.Add(i);
                gv.Add((r + g + b) / 3);
            }
        }
        if (gi.Count < 2) throw new Exception("No grey ramp in palette");

        // Existing top-down grid.
        byte[][] grid = new byte[newH][];
        for (int y = 0; y < newH; y++) grid[y] = new byte[stride];
        for (int y = 0; y < h; y++)
        {
            int srcRow = offBits + (h - 1 - y) * stride;
            Buffer.BlockCopy(src, srcRow, grid[y], 0, stride);
        }

        // Shared metrics: every Cyrillic glyph uses the same scale and baseline,
        // so letters sit on the same line instead of being fitted one by one.
        const float baselinePx = 12.0f;   // same baseline as the Latin atlas
        const float maxWidthPx = 10.5f;   // fill width, outline adds ~1 px
        const float topAllowPx = 0.5f;    // let diacritics touch the top edge
        const float bottomAllowPx = 0.5f;

        FontMetrics fm = MeasureFont(fontName, emPx, bold);
        float scX = maxWidthPx * 4.0f / fm.MaxWidth;
        float scY = (baselinePx + topAllowPx) * 4.0f / fm.AscH;
        float scD = ((16.0f - baselinePx) + bottomAllowPx) * 4.0f / fm.DescH;
        float scale = Math.Min(scX, Math.Min(scY, scD));

        Console.WriteLine("font metrics: maxW={0:F2} capH={1:F2} xhH={2:F2} ascH={3:F2} descH={4:F2} scale={5:F3}",
                          fm.MaxWidth / 4.0f, fm.CapH / 4.0f, fm.XhH / 4.0f,
                          fm.AscH / 4.0f, fm.DescH / 4.0f, scale);

        for (int giIndex = 0; giIndex < FontChars.Length; giIndex++)
        {
            int cell = STR_CELL + giIndex;
            int cx = (cell % 16) * 12;
            int cy = (cell / 16) * 16;
            byte[] glyph = RenderGlyph(FontChars[giIndex], fontName, emPx, bold, outlinePx,
                                       scale, baselinePx, gi.ToArray(), gv.ToArray());
            for (int yy = 0; yy < 16; yy++)
                for (int xx = 0; xx < 12; xx++)
                    grid[cy + yy][cx + xx] = glyph[yy * 12 + xx];
        }

        // Write bottom-up.
        for (int y = 0; y < newH; y++)
        {
            int dstRow = newOff + (newH - 1 - y) * stride;
            Buffer.BlockCopy(grid[y], 0, dst, dstRow, stride);
        }

        WriteAll(outBmp, dst);
        Console.WriteLine("font: {0} {1}px bold={2} outline={3} -> {4} ({5}x{6})",
                          fontName, emPx, bold, outlinePx, outBmp, w, newH);
        return 0;
    }

    // ----------------------------------------------------------------- main

    private static int Main(string[] args)
    {
        try
        {
            if (args.Length < 2) { Usage(); return 2; }

            switch (args[0].ToLowerInvariant())
            {
                case "extract":
                    return Extract(args[1], args[2]);

                case "build":
                    return Build(args[1], args[2]);

                case "verify":
                    return Verify(args[1], args[2]);

                case "dump":
                    return Dump(args[1], args.Length > 2 ? int.Parse(args[2], CultureInfo.InvariantCulture) : 0);

                case "font":
                    {
                        string font = args.Length > 3 ? args[3] : "Arial Narrow";
                        float em = args.Length > 4 ? float.Parse(args[4], CultureInfo.InvariantCulture) : 14.0f;
                        bool bold = args.Length > 5 ? (args[5] != "0") : true;
                        float outline = args.Length > 6 ? float.Parse(args[6], CultureInfo.InvariantCulture) : 1.0f;
                        return Font(args[1], args[2], font, em, bold, outline);
                    }

                default:
                    Usage();
                    return 2;
            }
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine("ERROR: " + ex.Message);
            return 1;
        }
    }

    private static void Usage()
    {
        Console.WriteLine("LocTool extract <ipa> <outDir>");
        Console.WriteLine("LocTool build   <inDir> <outDir>");
        Console.WriteLine("LocTool verify  <ipa> <builtDir>");
        Console.WriteLine("LocTool dump    <builtDir> [table]");
        Console.WriteLine("LocTool font    <srcBmp> <outBmp> [font] [emPx] [bold 0/1] [outlinePx]");
    }
}
