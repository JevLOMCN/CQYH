using System.Security.Cryptography;
using System.Text;

namespace Wushuang.Launcher.Core;

public static class ShippingApproval
{
    public const string RelativePath = "Binaries/Win64/MMOGame-Win64-Shipping.exe";
    private const string Original = "084CECE9319D45D5DCD9702C79D7C78DC922C0ADE300C965ED1B32B5D058D26E";
    private const string Publisher = "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEg9e5OCQduahFu/fGOydi//jFU7EdojI5k4DoOwRpSje5CqYkpPaEj5k+xDvADmWv9oYgyrB7+MOmu3c9ORGp9Q==";

    public static bool VerifySignature(byte[] digest, byte[] signature)
    {
        if (digest.Length != 32 || signature.Length != 64) return false;
        using var ec = ECDsa.Create();
        ec.ImportSubjectPublicKeyInfo(Convert.FromBase64String(Publisher), out _);
        var message = Encoding.ASCII.GetBytes("CQYH/Shipping/win-x64/v1/" + Convert.ToHexString(digest));
        return ec.VerifyData(message, signature, HashAlgorithmName.SHA256,
            DSASignatureFormat.IeeeP1363FixedFieldConcatenation);
    }

    private static bool Accept(byte[] digest, string sidecar)
    {
        if (Convert.ToHexString(digest) == Original) return true;
        if (!File.Exists(sidecar)) return false;
        using var input = File.OpenRead(sidecar);
        if (input.Length != 64) return false;
        var sig = new byte[64];
        input.ReadExactly(sig);
        return VerifySignature(digest, sig);
    }

    public static bool IsSupported(string path)
    {
        if (!File.Exists(path)) return false;
        using var input = File.OpenRead(path);
        return Accept(SHA256.HashData(input), path + ".sig");
    }

    public static async Task<bool> IsSupportedAsync(string path, string signature, CancellationToken ct)
    {
        if (!File.Exists(path)) return false;
        await using var input = File.OpenRead(path);
        return Accept(await SHA256.HashDataAsync(input, ct).ConfigureAwait(false), signature);
    }
}

