using System.Text.RegularExpressions;

namespace Wushuang.Launcher.Core;

public sealed class RegistrationRequest(
    string account,
    string password,
    string confirmPassword,
    string securityQuestion,
    string securityAnswer,
    string referralCode,
    string deviceCode,
    string promotionUuid,
    ServerEndpoint gameServer)
{
    public string Account { get; } = account;
    public string Password { get; } = password;
    public string ConfirmPassword { get; } = confirmPassword;
    public string SecurityQuestion { get; } = securityQuestion;
    public string SecurityAnswer { get; } = securityAnswer;
    public string ReferralCode { get; } = referralCode;
    public string DeviceCode { get; } = deviceCode;
    public string PromotionUuid { get; } = promotionUuid;
    public ServerEndpoint GameServer { get; } = gameServer;

    public string ToPayload()
    {
        if (!Regex.IsMatch(Account, "^[A-Za-z][A-Za-z0-9_]{5,11}$", RegexOptions.CultureInvariant))
            throw new ArgumentException("账号须为 6–12 位，以英文字母开头，仅含字母、数字或下划线。");
        if (Password.Length is < 6 or > 18)
            throw new ArgumentException("密码须为 6–18 位。");
        if (Password != ConfirmPassword)
            throw new ArgumentException("两次输入的密码不一致。");
        if (SecurityQuestion.Length is < 2 or > 18)
            throw new ArgumentException("密保问题须为 2–18 个字符。");
        if (SecurityAnswer.Length is < 2 or > 18)
            throw new ArgumentException("密保答案须为 2–18 个字符。");
        if (ReferralCode.Length > 64)
            throw new ArgumentException("推荐码过长。");

        string[] fields =
        [
            Account.ToLowerInvariant(),
            Password,
            SecurityQuestion,
            SecurityAnswer,
            ReferralCode,
            DeviceCode,
            PromotionUuid,
            GameServer.ToString()
        ];

        if (fields.Any(static f => f.Any(char.IsControl) || f.Contains('/')))
            throw new ArgumentException("注册信息不能含斜杠、换行或控制字符。");

        return string.Join('/', fields);
    }
}
