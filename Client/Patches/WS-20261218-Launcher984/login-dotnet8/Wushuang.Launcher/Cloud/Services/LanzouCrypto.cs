using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;

namespace LanzouDownloader.Services;

public static partial class LanzouCrypto
{
    private static readonly byte[] IlanzouAesKey = Encoding.UTF8.GetBytes("lanZouY-disk-app");

    private static readonly int[] AcwPosList =
    {
        15, 35, 29, 24, 33, 16, 1, 38, 10, 9,
        19, 31, 40, 27, 22, 23, 25, 13, 6, 11,
        39, 18, 20, 8, 14, 21, 32, 26, 2, 30,
        7, 4, 17, 5, 3, 28, 34, 37, 12, 36
    };

    private const string AcwMask = "3000176000856006061501533003690027800375";

    [GeneratedRegex(@"\barg1\s*=\s*['""]([0-9A-Fa-f]{40})['""]", RegexOptions.Compiled)]
    private static partial Regex Arg1Regex();

    public static string IlanzouEncryptHexUpper(string plain)
    {
        using var aes = Aes.Create();
        aes.Key = IlanzouAesKey;
        aes.Mode = CipherMode.ECB;
        aes.Padding = PaddingMode.PKCS7;
        using var encryptor = aes.CreateEncryptor();
        var bytes = Encoding.UTF8.GetBytes(plain);
        var encrypted = encryptor.TransformFinalBlock(bytes, 0, bytes.Length);
        return Convert.ToHexString(encrypted);
    }

    public static string IlanzouDecryptHex(string hexCipher)
    {
        using var aes = Aes.Create();
        aes.Key = IlanzouAesKey;
        aes.Mode = CipherMode.ECB;
        aes.Padding = PaddingMode.PKCS7;
        using var decryptor = aes.CreateDecryptor();
        var bytes = Convert.FromHexString(hexCipher.Trim());
        var decrypted = decryptor.TransformFinalBlock(bytes, 0, bytes.Length);
        return Encoding.UTF8.GetString(decrypted);
    }

    public static string? TrySolveAcwScV2(string html)
    {
        if (string.IsNullOrEmpty(html))
            return null;

        var match = Arg1Regex().Match(html);
        if (!match.Success)
            return null;

        var arg1 = match.Groups[1].Value;
        if (arg1.Length != 40)
            return null;

        var reordered = new char[40];
        for (int j = 0; j < AcwPosList.Length; j++)
        {
            int pos = AcwPosList[j] - 1;
            reordered[j] = arg1[pos];
        }

        var reorderedStr = new string(reordered);
        var sb = new StringBuilder(40);
        for (int i = 0; i < 40; i += 2)
        {
            var a = Convert.ToByte(reorderedStr.Substring(i, 2), 16);
            var b = Convert.ToByte(AcwMask.Substring(i, 2), 16);
            sb.Append((a ^ b).ToString("x2"));
        }

        return sb.ToString();
    }
}
