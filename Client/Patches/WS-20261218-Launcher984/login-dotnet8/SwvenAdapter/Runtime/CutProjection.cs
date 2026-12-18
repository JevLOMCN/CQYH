using System.Numerics;

internal readonly record struct CutAnchor(int X,int Y,int Axis)
{
    // UE3 world -> inverse camera rotation -> perspective. Keep both offsets
    // relative to the FOV axis until the UI knows the actual client dimensions.
    internal static bool Project(Vector3 delta,int pitch,int yaw,int roll,float fov,int axis,out CutAnchor result){
        result=default;
        if(!float.IsFinite(fov)||fov is <1 or >175||axis is <0 or >2)return false;
        const float u=MathF.Tau/65536;
        var (sp,cp)=MathF.SinCos((short)pitch*u);
        var (sy,cy)=MathF.SinCos((short)yaw*u);
        var (sr,cr)=MathF.SinCos((short)roll*u);
        var forward=new Vector3(cp*cy,cp*sy,sp);
        var right=new Vector3(sr*sp*cy-cr*sy,sr*sp*sy+cr*cy,-sr*cp);
        var up=new Vector3(-cr*sp*cy-sr*sy,-cr*sp*sy+sr*cy,cr*cp);
        float depth=Vector3.Dot(delta,forward);
        if(!float.IsFinite(depth)||depth<=1)return false;
        float factor=50000f/(depth*MathF.Tan(fov*MathF.PI/360f));
        float x=Vector3.Dot(delta,right)*factor,y=-Vector3.Dot(delta,up)*factor;
        if(!float.IsFinite(x)||!float.IsFinite(y)||MathF.Abs(x)>200000||MathF.Abs(y)>200000)return false;
        result=new((int)MathF.Round(x),(int)MathF.Round(y),axis);return true;
    }
}

