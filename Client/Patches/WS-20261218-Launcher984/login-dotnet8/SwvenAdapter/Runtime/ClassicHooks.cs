using System.Buffers.Binary;
using System.Security.Cryptography;

// Compiled-in, per-client callbacks only. Never load executable code from the patch directory.
internal sealed class ClassicHooks
{
    readonly InventoryGate inventory = new();
    int cutCount;
    internal readonly record struct CutHit(uint Target, int Amount, bool Critical=false);
    internal event Action<CutHit>? CutReceived;
    internal static bool Enabled { get; } = !File.Exists(Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "CQYHLauncher","ClassicHooks.off"));

    internal static bool SupportsSlots(string path)
    {
        if (!Enabled) return false;
        using var f = File.OpenRead(path);
        return Convert.ToHexString(SHA256.HashData(f)) ==
            "084CECE9319D45D5DCD9702C79D7C78DC922C0ADE300C965ED1B32B5D058D26E";
    }

    internal void Reset() { inventory.Reset(); cutCount=0; }
    internal bool Accept(ushort op, ReadOnlySpan<byte> frame) => inventory.Accept(op,frame);

    // Only after the standard WS decoder has checked the frame and both strings.
    // Do not reinterpret player chat, calculate damage, or duplicate the native combat packet.
    internal static bool TryCut(ReadOnlySpan<byte> b, out CutHit hit)
    {
        hit=default;
        if (b.Length is <30 or >32 || BinaryPrimitives.ReadUInt16LittleEndian(b)!=541 ||
            BinaryPrimitives.ReadUInt16LittleEndian(b[2..])!=b.Length ||
            BinaryPrimitives.ReadUInt32LittleEndian(b[4..])!=0 ||
            BinaryPrimitives.ReadUInt32LittleEndian(b[12..])!=1 ||
            BinaryPrimitives.ReadUInt32LittleEndian(b[16..])!=0 ||
            !b[20..].StartsWith("切割-"u8) || b[^1]!=0 || b[^2]!=0) return false;
        uint target=BinaryPrimitives.ReadUInt32LittleEndian(b[8..]);
        if ((target>>28)!=1 || b[27]=='0') return false;
        int amount=0;
        foreach (byte c in b[27..^2]) {
            if(c<'0'||c>'9')return false;
            amount=10*amount+c-'0';
        }
        if(amount is <1 or >200)return false;
        hit=new(target,amount);
        return true;
    }

    internal bool ObserveMapped(int op, ReadOnlySpan<byte> frame, Action<string> log)
    {
        if(op!=541 || !TryCut(frame,out var hit)) return false;
        if(!Enabled)return true;
        if(++cutCount==1)log("ClassicHooks: first monster cut received. Private notification consumed.");
        try { CutReceived?.Invoke(hit); }
        catch(Exception ex) when(ex is not OutOfMemoryException) {
            CutReceived=null;
            log("ClassicHooks: disabled failed cut subscriber for this connection.");
        }
        return true;
    }
}
