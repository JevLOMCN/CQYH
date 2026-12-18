using System.Security.Cryptography;
using System.Text;
using Org.BouncyCastle.Crypto;
using Org.BouncyCastle.Crypto.Engines;
using Org.BouncyCastle.Crypto.Parameters;

namespace Wushuang.Launcher.Core;

public static class LegacyListEncryption
{
    private const string EncryptedLinePrefix = "===";
    private const string UpdatesSection = "[更新列表]";
    private const string ServersSection = "[服务器列表]";

    public static string DecodeList(string text, string key)
    {
        var lines = text.Replace("\r\n", "\n").Split('\n').ToList();
        var first = lines.FindIndex(static l => !string.IsNullOrWhiteSpace(l));
        if (first < 0)
            return text;

        if (lines[first].Trim().StartsWith(EncryptedLinePrefix, StringComparison.Ordinal))
            return Decrypt(ConcatEncrypted(lines, first, lines.Count), key, requireServersSection: true);

        var updatesIdx = lines.FindIndex(static l => l.Trim() == UpdatesSection);
        if (updatesIdx < 0)
            return text;

        int nextSection;
        for (nextSection = updatesIdx + 1; nextSection < lines.Count && !lines[nextSection].TrimStart().StartsWith('['); nextSection++)
        {
        }

        int encStart;
        for (encStart = updatesIdx + 1; encStart < nextSection && string.IsNullOrWhiteSpace(lines[encStart]); encStart++)
        {
        }

        if (encStart == nextSection || !lines[encStart].Trim().StartsWith(EncryptedLinePrefix, StringComparison.Ordinal))
            return text;

        var decrypted = Decrypt(ConcatEncrypted(lines, encStart, nextSection), key, requireServersSection: false);
        lines.RemoveRange(encStart, nextSection - encStart);
        lines.Insert(encStart, decrypted);
        return string.Join('\n', lines);
    }

    private static string ConcatEncrypted(List<string> lines, int start, int end) =>
        string.Concat(lines.Skip(start).Take(end - start)
            .Select(static l => l.Trim())
            .Select(static l => l.StartsWith(EncryptedLinePrefix, StringComparison.Ordinal)
                ? l[EncryptedLinePrefix.Length..]
                : l));

    private static string Decrypt(string base64, string key, bool requireServersSection)
    {
        if (string.IsNullOrEmpty(key))
            throw new InvalidDataException("列表已加密，请在 LauncherBuild.props 配置列表密钥并重新发布。");

        try
        {
            var cipher = Convert.FromBase64String(base64);
            if (cipher.Length is < 10 or > 2_097_152)
                throw new FormatException();

            var keyBytes = Encoding.Unicode.GetBytes(key);
            if (keyBytes.Length > 56)
                keyBytes = SHA1.HashData(keyBytes);
            if (keyBytes.Length < 4)
                keyBytes = keyBytes.Concat(keyBytes).ToArray();

            var plain = new byte[cipher.Length - 8];
            try
            {
                var engine = new BlowfishEngine();
                engine.Init(false, new KeyParameter(keyBytes));
                var iv = cipher[..8];
                var blocks = plain.Length / 8;
                var rem = plain.Length % 8;
                var fullBlocks = rem == 0 ? blocks : Math.Max(0, blocks - 1);

                for (var i = 0; i < fullBlocks; i++)
                {
                    var off = i * 8;
                    engine.ProcessBlock(cipher, off + 8, plain, off);
                    for (var j = 0; j < 8; j++)
                        plain[off + j] ^= iv[j];
                    Array.Copy(cipher, off + 8, iv, 0, 8);
                }

                if (rem != 0 && blocks > 0)
                {
                    var off = fullBlocks * 8;
                    var last = new byte[8];
                    var decrypted = new byte[8];
                    engine.ProcessBlock(cipher, off + 8, decrypted, 0);
                    for (var k = 0; k < 8; k++)
                        decrypted[k] ^= iv[k];
                    Array.Copy(cipher, off + 16, last, 0, rem);
                    Array.Copy(decrypted, rem, last, rem, 8 - rem);
                    engine.ProcessBlock(last, 0, plain, off);
                    for (var l = 0; l < 8; l++)
                        plain[off + l] ^= iv[l];
                    Array.Copy(decrypted, 0, plain, off + 8, rem);
                }
                else if (blocks == 0)
                {
                    engine.Init(true, new KeyParameter(keyBytes));
                    var stream = new byte[8];
                    for (var m = 0; m < rem; m++)
                    {
                        engine.ProcessBlock(iv, 0, stream, 0);
                        plain[m] = (byte)(cipher[8 + m] ^ stream[0]);
                        Array.Copy(iv, 1, iv, 0, 7);
                        iv[7] = cipher[8 + m];
                    }
                }

                var text = new UnicodeEncoding(false, false, true).GetString(plain).TrimStart('\ufeff');
                if (text.Any(static c => char.IsControl(c) && c is not ('\t' or '\n' or '\r'))
                    || (requireServersSection
                        ? !text.Contains(ServersSection, StringComparison.Ordinal)
                        : !text.Contains('|')))
                {
                    throw new FormatException();
                }

                return text;
            }
            finally
            {
                CryptographicOperations.ZeroMemory(keyBytes);
                CryptographicOperations.ZeroMemory(plain);
            }
        }
        catch (Exception ex) when (ex is FormatException or ArgumentException or CryptoException)
        {
            throw new InvalidDataException("列表解密失败，请检查源码配置中的列表密钥及加密文件。", ex);
        }
    }
}
