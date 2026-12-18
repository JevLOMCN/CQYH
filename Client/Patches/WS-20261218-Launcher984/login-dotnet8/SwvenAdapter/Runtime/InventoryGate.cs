using System.Buffers.Binary;

// One per downstream connection. Server capacity is not the length of a UE3 array.
internal sealed class InventoryGate
{
    private int main = -1, warehouse = -1, resource = -1;
    private static int Maximum(int container) => container switch { 1 => 64, 2 or 7 => 216, _ => 256 };
    private int Open(int container) => container switch { 1 => main, 2 => warehouse, 7 => resource, _ => -1 };
    public void Reset() => main = warehouse = resource = -1;
    private bool Valid(int container, int slot, bool swap)
    {
        if (container >= 9 || slot >= Maximum(container)) return false;
        // Existing items can be present after an unlock expires. Never hide them or block their deletion.
        return !swap || Open(container) < 0 || slot < Open(container);
    }
    public bool Accept(ushort op, ReadOnlySpan<byte> frame)
    {
        switch(op)
        {
            case 15:
                if (frame.Length != 11 || frame[3] > 64 || frame[4] > 216 || frame[9] > 216) return false;
                main = frame[3]; warehouse = frame[4]; resource = frame[9];
                return true;
            case 137:
                if (frame.Length != 4 || frame[2] >= 9 || frame[3] > Maximum(frame[2])) return false;
                switch(frame[2]) { case 1: main = frame[3]; break; case 2: warehouse = frame[3]; break; case 7: resource = frame[3]; break; }
                return true;
            case 129:
                return frame.Length == 6 && Valid(frame[2],frame[3],true) && Valid(frame[4],frame[5],true);
            case 130:
                return frame.Length == 4 && Valid(frame[2],frame[3],false);
            case 17: case 128:
                int pos = op == 17 ? 10 : 4;
                if (frame.Length < pos || BinaryPrimitives.ReadUInt16LittleEndian(frame[2..]) != frame.Length) return false;
                var ids = new HashSet<ulong>();
                var slots = new HashSet<int>();
                try
                {
                    while (pos < frame.Length)
                    {
                        var item = frame[pos..];
                        if (item.Length < 34 || !Valid(item[13],item[14],false) ||
                            !ids.Add(BinaryPrimitives.ReadUInt64LittleEndian(item[1..])) ||
                            !slots.Add(item[13]*256+item[14]) || ids.Count > 512) return false;
                        SwvenGameplayCodec.Item19(item,out int used);
                        if (used < 34 || used > item.Length || pos + used + ids.Count * 4 > ushort.MaxValue) return false;
                        pos += used;
                    }
                    return op != 128 || ids.Count == 1;
                }
                catch (InvalidDataException) { return false; }
            default: return true;
        }
    }
}
