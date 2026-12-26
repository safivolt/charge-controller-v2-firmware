//
// Copyright (c) 2026 Safivolt Enterprises Ltd
//
// Renode model of a Sitronix ST7796S TFT controller in 4-wire SPI mode.
//
// Wiring (GPIO inputs of this peripheral):
//   #0  D/C    - low = command, high = data
//   #1  CS     - active low (optional; treated as always selected if unconnected)
//   #2  RESET  - active low hardware reset
//
// The SPI data stream is attached to an STM32SPI controller:
//   lcd: Video.ST7796S @ spi4
//
// Supported commands: SWRESET, SLPIN/SLPOUT, INVOFF/INVON, DISPOFF/DISPON,
// CASET, RASET, RAMWR, RAMWRC, MADCTL (MV/MX/MY/BGR), COLMOD (16 & 18 bit).
// All other commands (power, gamma, porch, ...) are accepted and ignored.
//
// The module is modelled as mounted in landscape: the Renode window is always
// width x height (default 480x320). The controller's native GRAM is
// height columns x width rows (320x480); with MADCTL.MV set (as the Zephyr
// overlay does) CASET/RASET address the window directly in x/y.
//
using System;

using Antmicro.Renode.Backends.Display;
using Antmicro.Renode.Core;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.SPI;

namespace Antmicro.Renode.Peripherals.Video
{
    public class ST7796S : AutoRepaintingVideo, ISPIPeripheral, IGPIOReceiver
    {
        public ST7796S(IMachine machine, int width = 480, int height = 320) : base(machine)
        {
            if(width <= 0 || height <= 0)
            {
                throw new ArgumentException("Screen dimensions must be positive");
            }
            frameWidth = width;
            frameHeight = height;
            nativeColumns = height;
            nativeRows = width;
            // GRAM is kept as big-endian RGB565, exactly as it arrives on the wire.
            Endianess = ELFSharp.ELF.Endianess.BigEndian;
            Reset();
        }

        public override void Reset()
        {
            lock(sync)
            {
                dcIsData = false;
                chipSelected = true;
                ResetController();
                ApplyGeometry(clear: true);
            }
        }

        public byte Transmit(byte data)
        {
            lock(sync)
            {
                if(!chipSelected || inHardwareReset)
                {
                    return 0;
                }

                if(!dcIsData)
                {
                    HandleCommand(data);
                }
                else
                {
                    HandleData(data);
                }
            }
            return 0; // write-only model
        }

        public void FinishTransmission()
        {
            // CS is tracked through GPIO #1; nothing to do here.
        }

        public void OnGPIO(int number, bool value)
        {
            lock(sync)
            {
                switch(number)
                {
                case DcPin:
                    dcIsData = value;
                    break;
                case CsPin:
                    chipSelected = !value;
                    break;
                case ResetPin:
                    if(!value && !inHardwareReset)
                    {
                        this.Log(LogLevel.Debug, "Hardware reset asserted");
                        ResetController();
                        ApplyGeometry(clear: true);
                    }
                    inHardwareReset = !value;
                    break;
                default:
                    this.Log(LogLevel.Warning, "Unexpected GPIO #{0} = {1}", number, value);
                    break;
                }
            }
        }

        // Monitor usage: sysbus.spi4.lcd SaveScreenshot "/tmp/lcd.png"
        public void SaveScreenshot(string path)
        {
            byte[] rgb;
            lock(sync)
            {
                var bgr = (madctl & MadctlBgr) == 0;
                rgb = new byte[frameWidth * frameHeight * 3];
                for(var i = 0; i < frameWidth * frameHeight; i++)
                {
                    int v = 0;
                    if(displayOn && !sleeping)
                    {
                        v = (gram[2 * i] << 8) | gram[2 * i + 1];
                        if(inverted)
                        {
                            v ^= 0xFFFF;
                        }
                    }
                    var r = (byte)(((v >> 11) & 0x1F) * 255 / 31);
                    var g = (byte)(((v >> 5) & 0x3F) * 255 / 63);
                    var b = (byte)((v & 0x1F) * 255 / 31);
                    rgb[3 * i] = bgr ? b : r;
                    rgb[3 * i + 1] = g;
                    rgb[3 * i + 2] = bgr ? r : b;
                }
            }
            System.IO.File.WriteAllBytes(path, EncodePng(rgb, frameWidth, frameHeight));
            this.Log(LogLevel.Info, "Screenshot saved to {0}", path);
        }

        public bool DisplayOn => displayOn;

        public bool Sleeping => sleeping;

        public bool Inverted => inverted;

        public byte MemoryAccessControl => madctl;

        protected override void Repaint()
        {
            lock(sync)
            {
                if(gram == null || buffer == null || buffer.Length != gram.Length)
                {
                    return;
                }

                if(!displayOn || sleeping)
                {
                    Array.Clear(buffer, 0, buffer.Length);
                    return;
                }

                if(inverted)
                {
                    for(var i = 0; i < gram.Length; i++)
                    {
                        buffer[i] = (byte)~gram[i];
                    }
                }
                else
                {
                    Buffer.BlockCopy(gram, 0, buffer, 0, gram.Length);
                }
            }
        }

        private void ResetController()
        {
            command = NoCommand;
            paramIndex = 0;
            sleeping = true;
            displayOn = false;
            inverted = false;
            madctl = 0;
            colmod = 0x66;
            pixelByteIndex = 0;
            xStart = 0;
            yStart = 0;
            xEnd = 0xFFFF;
            yEnd = 0xFFFF;
        }

        private void HandleCommand(byte cmd)
        {
            command = cmd;
            paramIndex = 0;
            pixelByteIndex = 0;

            switch(cmd)
            {
            case CmdNop:
                break;
            case CmdSwReset:
                ResetController();
                ApplyGeometry(clear: false);
                break;
            case CmdSleepIn:
                sleeping = true;
                break;
            case CmdSleepOut:
                sleeping = false;
                break;
            case CmdInvOff:
                inverted = false;
                break;
            case CmdInvOn:
                inverted = true;
                break;
            case CmdDispOff:
                displayOn = false;
                break;
            case CmdDispOn:
                displayOn = true;
                break;
            case CmdRamWr:
                cursorX = xStart;
                cursorY = yStart;
                break;
            case CmdRamWrC:
                break;
            default:
                this.Log(LogLevel.Noisy, "Command 0x{0:X2}", cmd);
                break;
            }
        }

        private void HandleData(byte data)
        {
            switch(command)
            {
            case CmdCaset:
                StoreAddressParam(data, ref xStart, ref xEnd);
                break;
            case CmdRaset:
                StoreAddressParam(data, ref yStart, ref yEnd);
                break;
            case CmdMadctl:
                if(paramIndex == 0)
                {
                    madctl = data;
                    ApplyGeometry(clear: false);
                }
                break;
            case CmdColmod:
                if(paramIndex == 0)
                {
                    colmod = data;
                    pixelByteIndex = 0;
                }
                break;
            case CmdRamWr:
            case CmdRamWrC:
                HandlePixelByte(data);
                break;
            default:
                // parameters for commands we don't model (gamma, power, ...)
                break;
            }
            paramIndex++;
        }

        private void StoreAddressParam(byte data, ref int start, ref int end)
        {
            switch(paramIndex)
            {
            case 0: start = (data << 8) | (start & 0xFF); break;
            case 1: start = (start & 0xFF00) | data; break;
            case 2: end = (data << 8) | (end & 0xFF); break;
            case 3: end = (end & 0xFF00) | data; break;
            }
        }

        private void HandlePixelByte(byte data)
        {
            var bytesPerPixel = ((colmod & 0x7) == 0x6) ? 3 : 2;
            pixelBytes[pixelByteIndex++] = data;
            if(pixelByteIndex < bytesPerPixel)
            {
                return;
            }
            pixelByteIndex = 0;

            byte hi, lo;
            if(bytesPerPixel == 2)
            {
                hi = pixelBytes[0];
                lo = pixelBytes[1];
            }
            else
            {
                // RGB666 (6 MSBs of each byte) -> RGB565
                var r = pixelBytes[0] >> 3;
                var g = pixelBytes[1] >> 2;
                var b = pixelBytes[2] >> 3;
                var v = (r << 11) | (g << 5) | b;
                hi = (byte)(v >> 8);
                lo = (byte)v;
            }
            WritePixel(cursorX, cursorY, hi, lo);
            AdvanceCursor();
        }

        private void WritePixel(int cx, int cy, byte hi, byte lo)
        {
            // Controller address -> native GRAM (column, row)
            var mv = (madctl & MadctlMv) != 0;
            var column = mv ? cy : cx;
            var row = mv ? cx : cy;
            if(column < 0 || row < 0 || column >= nativeColumns || row >= nativeRows)
            {
                return;
            }
            if((madctl & MadctlMx) != 0)
            {
                column = nativeColumns - 1 - column;
            }
            if((madctl & MadctlMy) != 0)
            {
                row = nativeRows - 1 - row;
            }

            // Landscape mounting: native rows run along the screen's x axis
            var x = row;
            var y = column;
            var idx = (y * frameWidth + x) * 2;
            gram[idx] = hi;
            gram[idx + 1] = lo;
        }

        private void AdvanceCursor()
        {
            var mv = (madctl & MadctlMv) != 0;
            var maxX = mv ? nativeRows : nativeColumns;
            var maxY = mv ? nativeColumns : nativeRows;

            cursorX++;
            if(cursorX > xEnd || cursorX >= maxX)
            {
                cursorX = xStart;
                cursorY++;
                if(cursorY > yEnd || cursorY >= maxY)
                {
                    cursorY = yStart;
                }
            }
        }

        private void ApplyGeometry(bool clear)
        {
            // Most ST7796S modules are wired BGR; with MADCTL.BGR set the
            // incoming RGB565 is shown as-is, otherwise red/blue are swapped.
            var format = (madctl & MadctlBgr) != 0 ? PixelFormat.RGB565 : PixelFormat.BGR565;

            if(clear || gram == null)
            {
                gram = new byte[frameWidth * frameHeight * 2];
            }
            Reconfigure(frameWidth, frameHeight, format);
        }

        private static byte[] EncodePng(byte[] rgb, int width, int height)
        {
            var raw = new byte[height * (width * 3 + 1)];
            for(var y = 0; y < height; y++)
            {
                raw[y * (width * 3 + 1)] = 0; // filter: none
                Buffer.BlockCopy(rgb, y * width * 3, raw, y * (width * 3 + 1) + 1, width * 3);
            }

            byte[] idat;
            using(var ms = new System.IO.MemoryStream())
            {
                using(var z = new System.IO.Compression.ZLibStream(ms, System.IO.Compression.CompressionLevel.Optimal, true))
                {
                    z.Write(raw, 0, raw.Length);
                }
                idat = ms.ToArray();
            }

            using(var png = new System.IO.MemoryStream())
            {
                png.Write(new byte[] { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A }, 0, 8);
                var ihdr = new byte[13];
                WriteBE(ihdr, 0, (uint)width);
                WriteBE(ihdr, 4, (uint)height);
                ihdr[8] = 8;  // bit depth
                ihdr[9] = 2;  // truecolour RGB
                WritePngChunk(png, "IHDR", ihdr);
                WritePngChunk(png, "IDAT", idat);
                WritePngChunk(png, "IEND", new byte[0]);
                return png.ToArray();
            }
        }

        private static void WritePngChunk(System.IO.Stream s, string type, byte[] data)
        {
            var header = new byte[8];
            WriteBE(header, 0, (uint)data.Length);
            for(var i = 0; i < 4; i++)
            {
                header[4 + i] = (byte)type[i];
            }
            s.Write(header, 0, 8);
            s.Write(data, 0, data.Length);

            var crc = 0xFFFFFFFFu;
            for(var i = 4; i < 8; i++)
            {
                crc = Crc32Step(crc, header[i]);
            }
            foreach(var b in data)
            {
                crc = Crc32Step(crc, b);
            }
            var tail = new byte[4];
            WriteBE(tail, 0, crc ^ 0xFFFFFFFFu);
            s.Write(tail, 0, 4);
        }

        private static uint Crc32Step(uint crc, byte b)
        {
            crc ^= b;
            for(var k = 0; k < 8; k++)
            {
                crc = (crc & 1) != 0 ? 0xEDB88320u ^ (crc >> 1) : crc >> 1;
            }
            return crc;
        }

        private static void WriteBE(byte[] buf, int offset, uint value)
        {
            buf[offset] = (byte)(value >> 24);
            buf[offset + 1] = (byte)(value >> 16);
            buf[offset + 2] = (byte)(value >> 8);
            buf[offset + 3] = (byte)value;
        }

        private readonly object sync = new object();
        private readonly int frameWidth;
        private readonly int frameHeight;
        private readonly int nativeColumns;
        private readonly int nativeRows;
        private readonly byte[] pixelBytes = new byte[3];

        private byte[] gram;

        private bool dcIsData;
        private bool chipSelected;
        private bool inHardwareReset;

        private int command;
        private int paramIndex;
        private int pixelByteIndex;

        private bool sleeping;
        private bool displayOn;
        private bool inverted;
        private byte madctl;
        private byte colmod;

        private int xStart, xEnd, yStart, yEnd;
        private int cursorX, cursorY;

        private const int DcPin = 0;
        private const int CsPin = 1;
        private const int ResetPin = 2;

        private const int NoCommand = -1;

        private const byte CmdNop = 0x00;
        private const byte CmdSwReset = 0x01;
        private const byte CmdSleepIn = 0x10;
        private const byte CmdSleepOut = 0x11;
        private const byte CmdInvOff = 0x20;
        private const byte CmdInvOn = 0x21;
        private const byte CmdDispOff = 0x28;
        private const byte CmdDispOn = 0x29;
        private const byte CmdCaset = 0x2A;
        private const byte CmdRaset = 0x2B;
        private const byte CmdRamWr = 0x2C;
        private const byte CmdMadctl = 0x36;
        private const byte CmdColmod = 0x3A;
        private const byte CmdRamWrC = 0x3C;

        private const byte MadctlMy = 0x80;
        private const byte MadctlMx = 0x40;
        private const byte MadctlMv = 0x20;
        private const byte MadctlBgr = 0x08;
    }
}
