using System.Buffers.Binary;

// Current MMOUIMonthlyCard::ConfirmRechargeMonthly (EA4000) calls CF7370:
// new622 {CardType=TypeEnum+1,u8 count}. Existing GS stores Supreme as type7.
static class SwvenPrivilegeCodec
{
    internal static bool TryUpClear(ReadOnlySpan<byte> clear,out byte[] result,out string reason)
    {
        result=[];reason="not monthly-card purchase";
        if(clear.Length<2||BinaryPrimitives.ReadUInt16LittleEndian(clear)!=622)return false;
        if(clear.Length!=4)throw new InvalidDataException("Current privilege purchase boundary");
        // Keep all pricing, wallet checks, duration and eligibility on the GS.
        // Hidden/unimplemented tiers go to its normal explicit rejection path.
        result=new byte[]{101,2,(byte)(clear[2] is 7 or 10?7:0),clear[3]}; // WS613.
        reason="confirmed Supreme purchase to authoritative backend";
        return true;
    }
}
