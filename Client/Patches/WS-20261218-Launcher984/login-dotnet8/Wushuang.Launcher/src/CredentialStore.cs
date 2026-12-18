using System.Security.Cryptography;
using System.Text.Json;
using Wushuang.Launcher.Core;

namespace Wushuang.Launcher;

public static class CredentialStore
{
    public sealed class SavedLogin
    {
        public string Account { get; set; } = "";
        public string Password { get; set; } = "";
    }

    public static SavedLogin? Load(string path)
    {
        if (!File.Exists(path))
            return null;
        if (new FileInfo(path).Length > 65536)
            throw new InvalidDataException("凭据文件大小无效。");

        var bytes = ProtectedData.Unprotect(File.ReadAllBytes(path), null, DataProtectionScope.CurrentUser);
        try
        {
            var login = JsonSerializer.Deserialize<SavedLogin>(bytes)
                        ?? throw new InvalidDataException("凭据为空。");
            if (login.Account is null || login.Password is null)
                throw new InvalidDataException("凭据字段无效。");
            AccountSession.ValidateCredentials(login.Account, login.Password);
            return login;
        }
        finally
        {
            CryptographicOperations.ZeroMemory(bytes);
        }
    }

    public static void Save(string path, string account, string password)
    {
        AccountSession.ValidateCredentials(account, password);
        var plain = JsonSerializer.SerializeToUtf8Bytes(new SavedLogin { Account = account, Password = password });
        byte[] protectedBytes;
        try
        {
            protectedBytes = ProtectedData.Protect(plain, null, DataProtectionScope.CurrentUser);
        }
        finally
        {
            CryptographicOperations.ZeroMemory(plain);
        }

        var full = Path.GetFullPath(path);
        Directory.CreateDirectory(Path.GetDirectoryName(full)!);
        var tmp = full + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            File.WriteAllBytes(tmp, protectedBytes);
            File.Move(tmp, full, overwrite: true);
        }
        finally
        {
            if (File.Exists(tmp))
                File.Delete(tmp);
        }
    }
}
