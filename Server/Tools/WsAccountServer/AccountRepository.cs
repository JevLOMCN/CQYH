using MySqlConnector;

namespace AccountServer;

public interface IAccountRepository
{
    Task<bool> ValidateAsync(string userName, string password, CancellationToken ct);
    Task<bool> ExistsAsync(string userName, CancellationToken ct);
    Task RegisterAsync(string userName, string password, string question, string answer, string invite, string qq, CancellationToken ct);
}

public sealed class AccountRepository(string connectionString) : IAccountRepository
{
    public async Task<bool> ValidateAsync(string userName, string password, CancellationToken ct)
    {
        await using var conn = new MySqlConnection(connectionString);
        await conn.OpenAsync(ct).ConfigureAwait(false);
        await using var cmd = new MySqlCommand(
            "SELECT Password FROM `user` WHERE UserName=@u LIMIT 1", conn);
        cmd.Parameters.AddWithValue("@u", userName);
        var result = await cmd.ExecuteScalarAsync(ct).ConfigureAwait(false);
        return result is string dbPassword
               && string.Equals(dbPassword, password, StringComparison.Ordinal);
    }

    public async Task<bool> ExistsAsync(string userName, CancellationToken ct)
    {
        await using var conn = new MySqlConnection(connectionString);
        await conn.OpenAsync(ct).ConfigureAwait(false);
        await using var cmd = new MySqlCommand(
            "SELECT 1 FROM `user` WHERE UserName=@u LIMIT 1", conn);
        cmd.Parameters.AddWithValue("@u", userName);
        var result = await cmd.ExecuteScalarAsync(ct).ConfigureAwait(false);
        return result is not null;
    }

    public async Task RegisterAsync(
        string userName,
        string password,
        string question,
        string answer,
        string invite,
        string qq,
        CancellationToken ct)
    {
        await using var conn = new MySqlConnection(connectionString);
        await conn.OpenAsync(ct).ConfigureAwait(false);
        await using var cmd = new MySqlCommand(
            """
            INSERT INTO `user`
              (UserName, Password, Question, Answer, QQ, Invite, RegisterTime, RealMoney)
            VALUES
              (@u, @p, @q, @a, @qq, @i, NOW(), 0)
            """, conn);
        cmd.Parameters.AddWithValue("@u", userName);
        cmd.Parameters.AddWithValue("@p", password);
        cmd.Parameters.AddWithValue("@q", question);
        cmd.Parameters.AddWithValue("@a", answer);
        cmd.Parameters.AddWithValue("@qq", string.IsNullOrWhiteSpace(qq) ? "" : qq);
        cmd.Parameters.AddWithValue("@i", string.IsNullOrWhiteSpace(invite) ? "" : invite);
        await cmd.ExecuteNonQueryAsync(ct).ConfigureAwait(false);
    }
}
