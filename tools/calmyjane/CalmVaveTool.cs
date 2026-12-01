// SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
// CalmVave host tool: talks to an FM-1 over Windows MIDI (winmm, no extra
// software). Used by Install-Overlay.ps1.
//
//   identify          firmware identity (update protocol cmd 17) and, on
//                     FM1 Open, the project protocol info
//   install <blob>    write the Calmy Jane overlay into the reserved user
//                     Flash strip, keeping the current sample bank
//
// Overlay install, using only the stock FM1 Open sample-bank commands:
//  1. read the current sample bank (if any) and save a backup file;
//  2. open a raw bank session reaching up to the end of the overlay strip,
//     stream [bank][0xFF filler][overlay], then cancel the session;
//  3. write the original bank back as a normal, validated bank. It ends
//     below the strip, so the overlay bytes stay in place.
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

public static class CalmVaveTool
{
    const uint SampleOffset = 69632, OverlayOffset = 450560, OverlayBytes = 65536;
    const int MHDR_DONE = 1;

    [StructLayout(LayoutKind.Sequential)]
    struct MIDIHDR
    {
        public IntPtr lpData; public uint dwBufferLength, dwBytesRecorded; public IntPtr dwUser;
        public uint dwFlags; public IntPtr lpNext, reserved; public uint dwOffset;
        [MarshalAs(UnmanagedType.ByValArray, SizeConst = 8)] public IntPtr[] dwReserved;
    }
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct MIDIINCAPS { public ushort wMid, wPid; public uint vDriverVersion; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string szPname; public uint dwSupport; }
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    struct MIDIOUTCAPS { public ushort wMid, wPid; public uint vDriverVersion; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string szPname; public ushort wTechnology, wVoices, wNotes, wChannelMask; public uint dwSupport; }

    [DllImport("winmm.dll")] static extern uint midiInGetNumDevs();
    [DllImport("winmm.dll")] static extern uint midiOutGetNumDevs();
    [DllImport("winmm.dll", CharSet = CharSet.Unicode)] static extern uint midiInGetDevCaps(UIntPtr id, ref MIDIINCAPS caps, uint size);
    [DllImport("winmm.dll", CharSet = CharSet.Unicode)] static extern uint midiOutGetDevCaps(UIntPtr id, ref MIDIOUTCAPS caps, uint size);
    [DllImport("winmm.dll")] static extern uint midiInOpen(out IntPtr h, uint id, IntPtr cb, IntPtr inst, uint flags);
    [DllImport("winmm.dll")] static extern uint midiInStart(IntPtr h);
    [DllImport("winmm.dll")] static extern uint midiInReset(IntPtr h);
    [DllImport("winmm.dll")] static extern uint midiInClose(IntPtr h);
    [DllImport("winmm.dll")] static extern uint midiInPrepareHeader(IntPtr h, IntPtr hdr, uint size);
    [DllImport("winmm.dll")] static extern uint midiInUnprepareHeader(IntPtr h, IntPtr hdr, uint size);
    [DllImport("winmm.dll")] static extern uint midiInAddBuffer(IntPtr h, IntPtr hdr, uint size);
    [DllImport("winmm.dll")] static extern uint midiOutOpen(out IntPtr h, uint id, IntPtr cb, IntPtr inst, uint flags);
    [DllImport("winmm.dll")] static extern uint midiOutClose(IntPtr h);
    [DllImport("winmm.dll")] static extern uint midiOutPrepareHeader(IntPtr h, IntPtr hdr, uint size);
    [DllImport("winmm.dll")] static extern uint midiOutUnprepareHeader(IntPtr h, IntPtr hdr, uint size);
    [DllImport("winmm.dll")] static extern uint midiOutLongMsg(IntPtr h, IntPtr hdr, uint size);

    public static Action<string> Log = Console.WriteLine;

    sealed class Port : IDisposable
    {
        IntPtr hin, hout;
        readonly List<IntPtr> buffers = new List<IntPtr>();
        readonly uint hsize = (uint)Marshal.SizeOf(typeof(MIDIHDR));
        readonly int flagsAt = (int)Marshal.OffsetOf(typeof(MIDIHDR), "dwFlags");
        readonly int recordedAt = (int)Marshal.OffsetOf(typeof(MIDIHDR), "dwBytesRecorded");
        readonly List<byte> partial = new List<byte>();
        readonly Queue<byte[]> received = new Queue<byte[]>();
        int next;

        public Port(string match)
        {
            int inId = -1, outId = -1;
            for (uint i = 0; i < midiInGetNumDevs(); i++)
            {
                var c = new MIDIINCAPS(); midiInGetDevCaps((UIntPtr)i, ref c, (uint)Marshal.SizeOf(c));
                if (c.szPname.IndexOf(match, StringComparison.OrdinalIgnoreCase) >= 0) { if (inId >= 0) throw new Exception("More than one MIDI input matches '" + match + "'"); inId = (int)i; }
            }
            for (uint i = 0; i < midiOutGetNumDevs(); i++)
            {
                var c = new MIDIOUTCAPS(); midiOutGetDevCaps((UIntPtr)i, ref c, (uint)Marshal.SizeOf(c));
                if (c.szPname.IndexOf(match, StringComparison.OrdinalIgnoreCase) >= 0) { if (outId >= 0) throw new Exception("More than one MIDI output matches '" + match + "'"); outId = (int)i; }
            }
            if (inId < 0 || outId < 0) throw new Exception("FM-1 MIDI ports not found (looking for '" + match + "'). Is it connected and not open in another app?");
            Check(midiInOpen(out hin, (uint)inId, IntPtr.Zero, IntPtr.Zero, 0), "midiInOpen (port busy in another app?)");
            Check(midiOutOpen(out hout, (uint)outId, IntPtr.Zero, IntPtr.Zero, 0), "midiOutOpen (port busy in another app?)");
            for (int i = 0; i < 32; i++)
            {
                IntPtr hdr = Marshal.AllocHGlobal((int)hsize);
                var h = new MIDIHDR { lpData = Marshal.AllocHGlobal(1024), dwBufferLength = 1024, dwReserved = new IntPtr[8] };
                Marshal.StructureToPtr(h, hdr, false);
                Check(midiInPrepareHeader(hin, hdr, hsize), "midiInPrepareHeader");
                Check(midiInAddBuffer(hin, hdr, hsize), "midiInAddBuffer");
                buffers.Add(hdr);
            }
            Check(midiInStart(hin), "midiInStart");
        }
        static void Check(uint r, string what) { if (r != 0) throw new Exception(what + " failed (" + r + ")"); }

        void Pump()
        {
            // Buffers complete in the order they were queued.
            for (int n = 0; n < buffers.Count; n++)
            {
                IntPtr hdr = buffers[next];
                if ((Marshal.ReadInt32(hdr, flagsAt) & MHDR_DONE) == 0) return;
                int count = Marshal.ReadInt32(hdr, recordedAt);
                IntPtr data = Marshal.ReadIntPtr(hdr, 0);
                for (int i = 0; i < count; i++)
                {
                    byte b = Marshal.ReadByte(data, i);
                    if (b == 0xF0) partial.Clear();
                    partial.Add(b);
                    if (b == 0xF7) { if (partial[0] == 0xF0) received.Enqueue(partial.ToArray()); partial.Clear(); }
                }
                midiInUnprepareHeader(hin, hdr, hsize);
                var h = new MIDIHDR { lpData = data, dwBufferLength = 1024, dwReserved = new IntPtr[8] };
                Marshal.StructureToPtr(h, hdr, false);
                midiInPrepareHeader(hin, hdr, hsize);
                midiInAddBuffer(hin, hdr, hsize);
                next = (next + 1) % buffers.Count;
            }
        }
        public void Drain() { Pump(); received.Clear(); }
        public byte[] Receive(int ms)
        {
            var until = DateTime.UtcNow.AddMilliseconds(ms);
            for (;;)
            {
                Pump();
                if (received.Count > 0) return received.Dequeue();
                if (DateTime.UtcNow > until) return null;
                Thread.Sleep(1);
            }
        }
        public void Send(byte[] sysex)
        {
            IntPtr hdr = Marshal.AllocHGlobal((int)hsize), data = Marshal.AllocHGlobal(sysex.Length);
            try
            {
                Marshal.Copy(sysex, 0, data, sysex.Length);
                var h = new MIDIHDR { lpData = data, dwBufferLength = (uint)sysex.Length, dwBytesRecorded = (uint)sysex.Length, dwReserved = new IntPtr[8] };
                Marshal.StructureToPtr(h, hdr, false);
                Check(midiOutPrepareHeader(hout, hdr, hsize), "midiOutPrepareHeader");
                Check(midiOutLongMsg(hout, hdr, hsize), "midiOutLongMsg");
                var until = DateTime.UtcNow.AddSeconds(2);
                while ((Marshal.ReadInt32(hdr, flagsAt) & MHDR_DONE) == 0 && DateTime.UtcNow < until) Thread.Sleep(0);
                midiOutUnprepareHeader(hout, hdr, hsize);
            }
            finally { Marshal.FreeHGlobal(data); Marshal.FreeHGlobal(hdr); }
        }
        public void Dispose()
        {
            if (hin != IntPtr.Zero)
            {
                midiInReset(hin);
                foreach (var hdr in buffers) { midiInUnprepareHeader(hin, hdr, hsize); Marshal.FreeHGlobal(Marshal.ReadIntPtr(hdr, 0)); Marshal.FreeHGlobal(hdr); }
                midiInClose(hin); hin = IntPtr.Zero;
            }
            if (hout != IntPtr.Zero) { midiOutClose(hout); hout = IntPtr.Zero; }
        }
    }

    // --- 7-bit packing shared by both protocols (LSB-first bit stream) ---
    static List<byte> Pack7(IEnumerable<byte> bytes)
    {
        var o = new List<byte>(); int bits = 0, value = 0;
        foreach (var b in bytes) { value |= b << bits; bits += 8; while (bits >= 7) { o.Add((byte)(value & 127)); value >>= 7; bits -= 7; } }
        if (bits > 0) o.Add((byte)(value & 127));
        return o;
    }
    static byte[] Unpack7(byte[] m, int from, int to)
    {
        var o = new List<byte>(); int value = 0, bits = 0;
        for (int i = from; i < to; i++) { value |= m[i] << bits; bits += 7; if (bits >= 8) { o.Add((byte)(value & 255)); value >>= 8; bits -= 8; } }
        return o.ToArray();
    }

    // --- Firmware update protocol: identity only (read-only) ---
    static byte[] UpdateFrame(byte command, byte[] payload)
    {
        int sum = 0; foreach (var b in payload) sum = (sum + b) & 255;
        var raw = new List<byte> { 0, 89, command, (byte)(payload.Length & 255), (byte)(payload.Length >> 8), 0 };
        raw.AddRange(payload); raw.Add((byte)(~sum & 255));
        var o = new List<byte> { 0xF0 }; o.AddRange(Pack7(raw)); o.Add(0xF7); return o.ToArray();
    }
    static string Identity(Port p)
    {
        for (int attempt = 0; attempt < 3; attempt++)
        {
            p.Drain(); p.Send(UpdateFrame(17, new byte[0]));
            var until = DateTime.UtcNow.AddMilliseconds(800);
            while (DateTime.UtcNow < until)
            {
                var m = p.Receive(100); if (m == null || m.Length < 10) continue;
                var raw = Unpack7(m, 1, m.Length - 1);
                if (raw.Length >= 7 && raw[0] == 0 && raw[1] == 89 && raw[2] == 17)
                    return Encoding.ASCII.GetString(raw, 6, raw.Length - 7).TrimEnd('\0');
            }
        }
        return null;
    }

    // --- FM1 Open project protocol ---
    static int token = new Random().Next(16384);
    static byte[] Query(Port p, byte command, params byte[] payload)
    {
        token = (token + 1) & 16383;
        var data = new List<byte> { 0xF0, 125, 70, 77, 2, command, (byte)(token & 127), (byte)(token >> 7) };
        data.AddRange(Pack7(payload));
        int sum = 0; for (int i = 1; i < data.Count; i++) sum += data[i];
        data.Add((byte)((-sum) & 127)); data.Add(0xF7);
        var packet = data.ToArray();
        for (int attempt = 0; attempt < 3; attempt++)
        {
            p.Send(packet);
            var until = DateTime.UtcNow.AddMilliseconds(1500);
            while (DateTime.UtcNow < until)
            {
                var m = p.Receive(200);
                if (m == null || m.Length < 10 || m[1] != 125 || m[2] != 70 || m[3] != 77 || m[4] != 2) continue;
                if (m[5] != (command | 64) || (m[6] | m[7] << 7) != token) continue;
                var r = Unpack7(m, 8, m.Length - 2);
                if (r.Length == 0) throw new Exception("Incomplete reply to command " + command);
                if (r[0] != 0) throw new DeviceException(command, r[0]);
                return r.Skip(1).ToArray();
            }
        }
        throw new Exception("No reply to command " + command + ". Is FM1 Open (CalmVave) firmware installed?");
    }
    public sealed class DeviceException : Exception
    {
        public readonly int Code;
        public DeviceException(int command, int code) : base("Device rejected command " + command + " (code " + code + ")") { Code = code; }
    }
    static byte[] Le32(uint v) { return new[] { (byte)v, (byte)(v >> 8), (byte)(v >> 16), (byte)(v >> 24) }; }
    static uint Get32(byte[] b, int at) { return (uint)(b[at] | b[at + 1] << 8 | b[at + 2] << 16 | b[at + 3] << 24); }

    static void WriteSession(Port p, byte[] data, bool commit, string label)
    {
        Query(p, 12, Le32((uint)data.Length));
        bool done = false;
        try
        {
            int lastPct = -1;
            for (int at = 0; at < data.Length; at += 128)
            {
                int n = Math.Min(128, data.Length - at);
                var payload = new byte[4 + n];
                Array.Copy(Le32((uint)at), payload, 4); Array.Copy(data, at, payload, 4, n);
                Query(p, 13, payload);
                int pct = (at + n) * 100 / data.Length;
                if (pct / 10 != lastPct / 10) { Log("  " + label + " " + pct + "%"); lastPct = pct; }
            }
            if (commit) { Query(p, 14); done = true; }
        }
        finally { if (!done) { try { Query(p, 16); } catch { } } }
    }

    public static string IdentifyDevice(string match)
    {
        using (var p = new Port(match))
        {
            var id = Identity(p);
            string info = "";
            try { var r = Query(p, 0); info = " | project protocol v" + r[0] + ", " + r[1] + " slots"; }
            catch (Exception e) { info = " | project protocol: " + e.Message; }
            return (id ?? "(no identity reply)") + info;
        }
    }

    public static void InstallOverlay(string match, string blobPath, string backupDir)
    {
        byte[] blob = File.ReadAllBytes(blobPath);
        if (blob.Length < 64 || blob.Length > OverlayBytes || Get32(blob, 0) != 0x314A4D43)
            throw new Exception("Not a CalmVave overlay blob: " + blobPath);
        using (var p = new Port(match))
        {
            var info = Query(p, 0);
            if (info.Length < 14 || info[0] != 4) throw new Exception("Device does not speak the FM1 Open V14 project protocol. Flash the CalmVave firmware first.");
            Log("Device: " + (Identity(p) ?? "?"));

            // 1. Back up the current sample bank.
            var status = Query(p, 11);
            byte[] bank = null;
            if (status[0] == 2)
            {
                uint size = Get32(status, 1);
                if (size > OverlayOffset - SampleOffset)
                    throw new Exception("Your sample bank (" + size + " bytes) reaches into the CalmVave strip. Shorten it to at most "
                        + (OverlayOffset - SampleOffset) + " bytes (~16.6 s) in the workbench first.");
                bank = new byte[size];
                Log("Reading sample bank (" + size + " bytes)...");
                for (uint at = 0; at < size; at += 64)
                {
                    byte n = (byte)Math.Min(64, size - at);
                    var part = Query(p, 15, Le32(at).Concat(new[] { n }).ToArray());
                    if (part.Length != n) throw new Exception("Short sample read");
                    Array.Copy(part, 0, bank, at, n);
                }
                Directory.CreateDirectory(backupDir);
                string backup = Path.Combine(backupDir, "sample-bank-" + DateTime.Now.ToString("yyyyMMdd-HHmmss") + ".bin");
                File.WriteAllBytes(backup, bank);
                Log("Sample bank backed up to " + backup);
            }
            else Log("No valid sample bank on the device (status " + status[0] + "); nothing to keep.");

            // 2. Raw session: [bank][filler][overlay], then cancel.
            uint stripAt = OverlayOffset - SampleOffset;
            var raw = new byte[stripAt + blob.Length];
            for (int i = 0; i < raw.Length; i++) raw[i] = 0xFF;
            if (bank != null) Array.Copy(bank, raw, bank.Length);
            Array.Copy(blob, 0, raw, stripAt, blob.Length);
            Log("Writing overlay (" + blob.Length + " bytes at user offset " + OverlayOffset + ")...");
            WriteSession(p, raw, false, "overlay");

            // 3. Put the sample bank back as a normal validated bank.
            if (bank != null)
            {
                Log("Restoring sample bank...");
                WriteSession(p, bank, true, "samples");
                var after = Query(p, 11);
                Log("Sample bank status " + after[0] + ", " + Get32(after, 1) + " bytes");
            }
            Log("CalmVave overlay installed. Hold OCT- and OCT+ for one second.");
        }
    }
}
