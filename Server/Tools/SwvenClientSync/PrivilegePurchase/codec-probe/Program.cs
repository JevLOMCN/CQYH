var request=Convert.FromHexString(args.Single());
if(!SwvenPrivilegeCodec.TryUpClear(request,out var result,out var meaning))throw new InvalidDataException("Not a privilege request");
Console.WriteLine(Convert.ToHexString(result));
