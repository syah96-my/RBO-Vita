# Generate the front panel skill icons from skills.def using Windows System.Drawing.
Add-Type -AssemblyName System.Drawing
$refs=if ($PSVersionTable.PSEdition -eq "Core") { "System.Text.RegularExpressions","System.Collections","System.Drawing.Common","System.Drawing.Primitives","System.Private.Windows.Core","System.Private.Windows.GdiPlus","System.ComponentModel.Primitives" } else { "System.Drawing" }
Add-Type -ReferencedAssemblies $refs -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Drawing.Text;
using System.IO;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;
using System.Collections.Generic;
public class SkillAtlas {
 static Graphics g;
 const int Gold=0xffd479,White=0xf8fbff,Mint=0x63eddb,Sky=0x85ccff,Fire=0xff8157,Blue=0x527fe8,Pink=0xff9aba,Purple=0xbb98fa,Dark=0x182a43;
 static Color C(int rgb){return Color.FromArgb(255,Color.FromArgb(rgb));}
 static PointF[] Points(int[] xy){
    var a=new PointF[xy.Length/2];
    for(int i=0;i<a.Length;i++)a[i]=new PointF(xy[i*2],xy[i*2+1]);return a;
 }
 static void Fill(int rgb,params int[] pts){
    using(var b=new SolidBrush(C(rgb)))g.FillPolygon(b,Points(pts));
 }
 static void Line(int rgb,float width,params int[] pts){
    using(var p=new Pen(C(rgb),width)){
        p.StartCap=p.EndCap=LineCap.Round;p.LineJoin=LineJoin.Round;
        g.DrawLines(p,Points(pts));
    }
 }
 static void Dot(int rgb,int x,int y,int r){
    using(var b=new SolidBrush(C(rgb)))g.FillEllipse(b,x-r,y-r,2*r,2*r);
 }
 static void Ring(int rgb,float w,int x,int y,int r){
    using(var p=new Pen(C(rgb),w))g.DrawEllipse(p,x-r,y-r,2*r,2*r);
 }
 static void Letter(string s,int x,int y,int width,int size,int color){
    using(var f=new Font("Segoe UI",size,FontStyle.Bold,GraphicsUnit.Pixel))
    using(var b=new SolidBrush(C(color)))
    using(var format=new StringFormat()){
        format.Alignment=StringAlignment.Center;format.LineAlignment=StringAlignment.Center;
        format.FormatFlags=StringFormatFlags.NoWrap;
        if(g.MeasureString(s,f).Width>width && size>12){Letter(s,x,y,width,size-1,color);return;}
        g.DrawString(s,f,b,new RectangleF(x,y,width,26),format);
    }
 }
 static void Card(int x,int w,int tone){
    using(var b=new LinearGradientBrush(new Rectangle(x,0,w,36),C(0x294363),C(0x0c1930),90f))
    using(var p=new Pen(C(tone),1)){
        g.FillRectangle(b,x+1,1,w-2,34);
        g.DrawRectangle(p,x+1,1,w-3,33);
    }
 }
 static void Star(int x,int y,int r,int c){
    int s=r/3;
    Fill(c,x,y-r,x+s,y-s,x+r,y,x+s,y+s,x,y+r,x-s,y+s,x-r,y,x-s,y-s);
 }
 static void Blade(){
    Fill(Sky,-8,2,8,-14,16,-16,14,-8,-2,8);
    Fill(White,-8,2,8,-14,16,-16,-5,5);
    Line(Gold,4,-6,6,-14,14);Line(Gold,3,-12,0,0,12);Dot(Fire,-14,14,3);
 }
 static void Arrow(){
    Line(White,3,-12,12,10,-10);
    Fill(Mint,16,-16,12,-3,9,-9,3,-12);
    Line(Mint,3,-14,8,-14,14,-8,14);
 }
 static void Flame(){
    Fill(Fire,0,-17,8,-7,11,-10,14,3,10,12,0,16,-11,12,-14,2,-9,-9,-6,-3);
    Fill(Gold,0,-8,8,5,5,12,0,15,-7,11,-8,4,-4,6);
    Fill(White,0,1,4,10,0,14,-4,10);
 }
 static void Bolt(){
    Fill(Gold,0,-16,12,-16,4,-4,13,-4,-7,17,-3,3,-12,3);
    Fill(White,0,-16,5,-16,-3,-1,-9,0);
 }
 static void Shield(){
    Fill(Gold,-14,-11,0,-16,14,-11,12,6,0,17,-12,6);
    Fill(Blue,-10,-8,0,-12,10,-8,8,5,0,12,-8,5);
    Fill(Sky,0,-12,10,-8,8,5,0,12);Star(0,0,7,White);
 }
 static void Icon(string name){
    var save=g.Save();
    switch(name){
    case "blade":Blade();break;
    case "twin":Blade();g.ScaleTransform(-1,1);Blade();break;
    case "shield":Shield();break;
    case "burst":
        for(int i=0;i<8;i++){Fill(Fire,-5,-6,0,-19,5,-6);g.RotateTransform(45);}
        Dot(Gold,0,0,10);Star(0,0,13,White);break;
    case "shout":
        Fill(Pink,-14,-4,-8,-4,3,-13,3,12,-8,4,-14,4);
        Line(White,3,-10,5,-7,13);Line(Gold,3,9,-6,13,-11);Line(Gold,3,10,0,17,0);Line(Gold,3,9,6,14,11);break;
    case "arrow":Arrow();Star(-10,-7,6,Gold);break;
    case "arrows":g.ScaleTransform(.83f,.83f);g.TranslateTransform(-5,-5);Arrow();g.TranslateTransform(10,10);Arrow();break;
    case "rain":g.RotateTransform(135);g.ScaleTransform(.55f,.55f);g.TranslateTransform(-14,-14);for(int j=0;j<3;j++){Arrow();g.TranslateTransform(14,14);}break;
    case "target":Ring(Mint,3,0,0,13);Dot(Gold,0,0,5);for(int i=0;i<4;i++){Line(White,2,0,-9,0,-18);g.RotateTransform(90);}break;
    case "fire":Flame();break;
    case "ice":for(int i=0;i<6;i++){Line(Sky,3,0,0,0,-16);Line(White,2,-4,-13,0,-9,4,-13);g.RotateTransform(60);}Dot(White,0,0,4);break;
    case "bolt":Bolt();break;
    case "storm":Dot(Blue,-9,-6,7);Dot(Sky,1,-9,9);Dot(Sky,10,-5,6);g.TranslateTransform(0,6);g.ScaleTransform(.72f,.72f);Bolt();break;
    case "soul":Dot(Purple,0,0,12);Dot(White,0,0,7);Star(-12,-10,7,Pink);Star(13,9,6,Mint);break;
    case "wall":g.ScaleTransform(.64f,.8f);g.TranslateTransform(-15,4);Flame();g.TranslateTransform(30,0);Flame();g.TranslateTransform(-15,-8);Flame();break;
    case "meteor":Fill(Fire,-14,0,16,-16,12,-2,18,-5,3,13);Dot(Gold,-5,5,11);Dot(White,-5,5,6);break;
    case "crystals":for(int i=0;i<3;i++){int x=i*10-10,y=i==1?-17:-8;Fill(Sky,x-6,5,x,y,x+6,5,x,15);Fill(White,x-6,5,x,y,x,13);}break;
    case "stone":Fill(Gold,-16,6,-10,-10,5,-15,16,-1,10,12,-7,15);Fill(0xc88360,-7,15,-2,-2,16,-1,10,12);Fill(White,-10,-10,5,-15,-2,-2);break;
    case "aura":Ring(Mint,2,0,0,15);Ring(Sky,2,0,0,10);Star(0,0,10,White);break;
    case "heal":Line(Mint,10,-11,0,11,0);Line(Mint,10,0,-11,0,11);Star(11,-10,6,White);break;
    case "bless":Star(0,0,18,Gold);Star(13,-10,6,White);Star(-12,10,6,White);Dot(White,0,0,4);break;
    case "wings":for(int i=0;i<2;i++){Fill(White,1,-3,18,-14,16,-5,8,0,16,-2,12,5,6,7,10,7,2,13);g.ScaleTransform(-1,1);}Star(0,0,7,Gold);break;
    case "bell":Dot(Gold,0,-5,10);Fill(Gold,-10,-5,10,-5,11,5,16,10,-16,10,-11,5);Dot(White,0,13,3);Line(White,3,-5,-7,-6,0);break;
    case "sun":Dot(Gold,0,0,10);Dot(White,0,0,6);for(int i=0;i<8;i++){Line(Gold,3,0,-13,0,-17);g.RotateTransform(45);}break;
    case "portal":Ring(Purple,3,0,0,14);Line(White,3,-6,0,8,0);Line(White,3,1,-6,8,0,1,6);break;
    case "slow":for(int i=0;i<2;i++){Line(Pink,5,-11,-11,0,-2,11,-11);g.TranslateTransform(0,13);}break;
    case "loot":Fill(Gold,-9,-16,10,-16,5,-7,14,2,12,12,0,15,-12,12,-14,2,-4,-7);Line(Fire,3,-7,-7,7,-7);Star(0,4,8,White);break;
    case "poison":Dot(Mint,0,-3,14);Fill(Mint,-8,7,8,7,8,14,-8,14);Dot(Dark,-6,-3,4);Dot(Dark,6,-3,4);Line(Dark,2,0,10,0,14);break;
    case "sand":for(int i=0;i<8;i++){Dot(Gold,(i*13%29)-14,12-i*4,2+i%3);}break;
    case "hide":Fill(Purple,-18,0,-6,-9,6,-9,18,0,6,9,-6,9);Dot(Dark,0,0,7);Line(White,3,-13,13,13,-13);break;
    case "cart":Line(White,3,-17,-14,-12,-14,-6,7,12,7);Fill(Gold,-8,-9,17,-9,12,3,-5,3);Dot(Sky,-5,13,3);Dot(Sky,10,13,3);break;
    case "coin":Dot(Gold,0,0,16);Ring(0xcd7536,2,0,0,12);Line(White,3,-5,-6,5,-6,-5,6,5,6);break;
    default:throw new Exception(name);
    }
    g.Restore(save);
 }

 public static void Bake(string dir){
    var rows=new List<string[]>();
    foreach(string l in File.ReadAllLines(Path.Combine(dir,"skills.def"))){
        if(!l.StartsWith("ROW("))continue;
        var a=new List<string>();
        foreach(Match m in Regex.Matches(l,"\"([^\"]+)\""))a.Add(m.Groups[1].Value);
        if(a.Count!=13)throw new Exception(l);
        rows.Add(a.ToArray());
    }
    int height=rows.Count*72;
    using(var bmp=new Bitmap(640,height+24,PixelFormat.Format32bppArgb))
    using(g=Graphics.FromImage(bmp)){
        g.Clear(C(0x091329));
        g.SmoothingMode=SmoothingMode.AntiAlias;
        g.TextRenderingHint=TextRenderingHint.AntiAliasGridFit;
        for(int mode=0;mode<2;mode++)
        for(int i=0;i<rows.Count;i++){
            bool narrow=mode!=0;
            int cls=narrow?104:124,head=narrow?152:184,w=narrow?83:114;
            string[] a=rows[i];g.ResetTransform();g.TranslateTransform(0,(i+mode*rows.Count)*36);
            int first=rows.FindIndex(r=>r[0]==a[0]),count=rows.FindAll(r=>r[0]==a[0]).Count;
            Card(0,cls,Mint);Letter(a[0],24,4,cls-26,narrow?15:18,Mint);
            Card(cls,head-cls,count>1?Gold:0x6a88a2);
            Letter((i-first+1)+"/"+count,cls,4,head-cls,narrow?16:18,count>1?Gold:0xc4d8e9);
            for(int k=0;k<4;k++){
                int x=head+k*w;
                Card(x,w,0x708ca8);
                var st=g.Save();g.TranslateTransform(x+(narrow?15:19),18);
                float scale=narrow?.60f:.76f;g.ScaleTransform(scale,scale);
                Icon(a[2+3*k]);g.Restore(st);
                string label=a[1+3*k];
                if(narrow){
                    if(label=="Loud Voice")label="Shout";
                    if(label=="Holy Light")label="Holy";
                    if(label=="Lightning")label="L. Bolt";
                    if(label=="Magnum")label="Break";
                    if(label=="Soul Strike")label="Soul";
                    if(label=="Frost Diver")label="Frost";
                    if(label=="AGI Down")label="AGI -";
                    if(label=="AGI Up")label="AGI +";
                    if(label=="Fire Wall")label="Wall";
                    if(label=="Fire Ball")label="Fireball";
                }
                int pad=narrow?26:33;
                Letter(label,x+pad,4,w-pad-2,narrow?15:18,White);
            }
        }
        g.ResetTransform();g.TranslateTransform(0,height);
        g.CompositingMode=CompositingMode.SourceCopy;
        using(var clear=new SolidBrush(Color.Transparent))g.FillRectangle(clear,0,0,640,24);
        g.CompositingMode=CompositingMode.SourceOver;
        Line(Gold,2.5f,4,12,20,12);Line(Gold,2.5f,13,6,20,12,13,18);
        Line(Gold,2.5f,28,12,44,12);Line(Gold,2.5f,35,6,28,12,35,18);
        g.ResetTransform();
        var bits=bmp.LockBits(new Rectangle(0,0,640,height+24),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
        byte[] data=new byte[640*(height+24)*4];Marshal.Copy(bits.Scan0,data,0,data.Length);bmp.UnlockBits(bits);
        File.WriteAllBytes(Path.Combine(dir,"skills.bgra"),data);
        for(int mode=0;mode<2;mode++)
        using(var preview=new Bitmap((mode==0?640:484)+28,rows.Count*44+20))
        using(var canvas=Graphics.FromImage(preview)){
            canvas.Clear(C(0x101a29));
            for(int i=0;i<rows.Count;i++){
                int w=mode==0?640:484,y=14+44*i;
                canvas.DrawImage(bmp,new Rectangle(14,y,w,36),0,(i+rows.Count*mode)*36,w,36,GraphicsUnit.Pixel);
                canvas.DrawImage(bmp,new Rectangle(16,y+6,24,24),0,height,24,24,GraphicsUnit.Pixel);
            }
            preview.Save(Path.Combine(dir,mode==0?"../skill-preview.png":"../skill-narrow.png"),ImageFormat.Png);
        }
    }
 }
}
'@
[SkillAtlas]::Bake($PSScriptRoot)
