using System.Buffers.Binary;
using System.Text;
using SwvenClientSync.Candidate;

int checks = 0;
bool EncodeAck(ReadOnlySpan<byte> packet, out byte[] output, out string error) => BoundedRoleCodec.TryEncodeCreateAck(packet, out output, out error, allowExperimentalZeroPrefix: true);
bool EncodeList(ReadOnlySpan<byte> packet, out byte[] output, out string error) => BoundedRoleCodec.TryEncodeList(packet, out output, out error, allowExperimentalZeroPrefix: true);
void Check(bool condition, string label) { checks++; if (!condition) throw new Exception(label); }
void Put(byte[] b, int p, uint value) => BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(p, 4), value);
byte[] Role(uint id = 513, string name = "Test123") {
    var r = new byte[94]; Put(r, 0, id); Encoding.UTF8.GetBytes(name).CopyTo(r, 4);
    r[61] = 6; r[62] = 2; r[63] = 3; r[64] = 4; r[65] = 5; r[67] = 37;
    Put(r, 68, 147); Put(r, 73, 0x06123456); Put(r, 77, 0x06789abc); Put(r, 81, 100);
    Put(r, 85, 0x12345678); Put(r, 89, 0x23456789); return r;
}
byte[] Ack(byte[] role) { var p = new byte[96]; p[0] = 0xed; p[1] = 3; role.CopyTo(p, 2); return p; }
byte[] List(params byte[][] roles) { var p = new byte[849]; p[0] = 0xec; p[1] = 3; p[2] = (byte)roles.Length; for (int i = 0; i < roles.Length; i++) roles[i].CopyTo(p, 3 + i * 94); return p; }
void Reject(byte[] role, string label) { Check(!EncodeAck(Ack(role), out var p, out var e) && p.Length == 0 && e.Length > 0, label); }

Check(!BoundedRoleCodec.TryEncodeList(List(Role()), out var gatedList, out _) && gatedList.Length == 0, "nonempty prefix hypothesis defaults closed");
Check(!BoundedRoleCodec.TryEncodeCreateAck(Ack(Role()), out var gatedAck, out _) && gatedAck.Length == 0, "create prefix hypothesis defaults closed");
Check(BoundedRoleCodec.TryEncodeList(List(), out _, out _), "existing explicit empty experiment remains available");
Check(EncodeList(List(), out var empty, out _) && empty.Length == 1359 && empty.All(x => x == 0), "empty account encodes only neutral new data");
Check(EncodeAck(Ack(Role()), out var encoded, out _) && encoded.Length == 158, "create size");
var r = encoded.AsSpan(8);
Check(r[61] == 1 && r[87] == 2, "ID byte order");
int[] np = {45,47,91,68,48,109,56}; byte[] name = Encoding.UTF8.GetBytes("Test123");
for (int i = 0; i < 7; i++) Check(r[np[i]] == name[i], "name mapping");
Check(r[90] == 6 && r[71] == 2 && r[7] == 3 && r[81] == 4 && r[13] == 5 && r[39] == 37 && r[21] == 147, "public character fields");
Check(r[133] == 0x56 && r[128] == 0x34 && r[59] == 0x12 && r[86] == 0xbc && r[10] == 0x9a && r[51] == 0x78 && r[40] == 6 && r[62] == 6, "appearance and coupled high bytes");
Check(r[111] == 0x78 && r[84] == 0x56 && r[94] == 0x34 && r[92] == 0x12 && r[72] == 0x89 && r[132] == 0x67 && r[119] == 0x45 && r[117] == 0x23, "save/delete times");
Check(encoded.AsSpan(0,8).ToArray().All(x => x == 0), "unknown prefix initialized");
for (int career = 0; career < 7; career++) for (int sex = 1; sex <= 2; sex++) {
    var source = Role((uint)(65535-career)); source[61] = (byte)career; source[62] = (byte)sex;
    Check(EncodeAck(Ack(source), out var result, out _) && result[98] == career && result[79] == sex, "seven careers and both sexes");
}
Check(EncodeAck(Ack(Role(1,"甲乙A")), out _, out _), "valid seven-byte UTF8");
Check(EncodeList(List(Enumerable.Range(1,9).Select(x=>Role((uint)x,"R"+x)).ToArray()), out var nine, out _) && nine[0] == 9 && nine.Length == 1359, "nine synthetic records");
Reject(Role(0), "zero ID"); Reject(Role(65536), "ID upper bytes"); Reject(Role(1,"12345678"), "eight-byte name"); Reject(Role(1,""), "empty name");
var bad=Role(); Array.Fill(bad,(byte)'A',4,32); Reject(bad,"missing NUL");
bad=Role();bad[4]=0xc0;bad[5]=0xaf;bad[6]=0;Reject(bad,"invalid UTF8");
foreach (int offset in new[]{66,72,36,60,93}) { bad=Role();bad[offset]=1;Reject(bad,"unknown nonzero field"); }
bad=Role();Put(bad,68,256);Reject(bad,"scene upper bytes");
bad=Role();Put(bad,68,uint.MaxValue);Reject(bad,"negative scene");
bad=Role();Put(bad,81,101);Reject(bad,"avatar2 unsupported");
bad=Role();Put(bad,81,uint.MaxValue);Reject(bad,"avatar2 signed sentinel unsupported");
bad=Role();Put(bad,77,0x07789abc);Reject(bad,"different avatar high bytes");
bad=Role();bad[61]=7;Reject(bad,"invalid career");bad=Role();bad[62]=0;Reject(bad,"invalid sex");bad=Role();bad[67]=0;
Check(BoundedRoleCodec.TryEncodeCreateAck(Ack(bad),out var levelZero,out _,true)&&levelZero[47]==0,"creation ACK preserves a pre-world zero level without inventing level one");
Check(!BoundedRoleCodec.TryEncodeList(List(bad),out _,out _,true),"listed established role still requires positive level");
var list=List(Role(),Role(65536));Check(!EncodeList(list,out var noPartial,out _)&&noPartial.Length==0,"late list failure cannot expose partially encoded output");
list=List();list[2]=10;Check(!EncodeList(list,out _,out _),"count overflow");
foreach(int size in new[]{0,1,2,95,97,848,850}) Check(!EncodeAck(new byte[size],out _,out _)&&!EncodeList(new byte[size],out _,out _),"strict packet lengths");
var wrong=Ack(Role());wrong[0]=0xec;Check(!EncodeAck(wrong,out _,out _),"wrong opcode");
Console.WriteLine($"PASS {checks} bounded synthetic checks; no sockets, live roles, or engine calls.");
