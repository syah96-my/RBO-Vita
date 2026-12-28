# Rebuild the six Vita move cards with Windows System.Drawing.
Add-Type -AssemblyName System.Drawing
$refs=if ($PSVersionTable.PSEdition -eq "Core") { "System.Drawing.Common","System.Drawing.Primitives","System.Private.Windows.Core","System.Private.Windows.GdiPlus","System.ComponentModel.Primitives" } else { "System.Drawing" }
Add-Type -ReferencedAssemblies $refs -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Drawing.Text;
using System.IO;
using System.Runtime.InteropServices;
public class RboGuide {
 static Color C(int rgb){return Color.FromArgb(255,Color.FromArgb(rgb));}
 const int Gold=0xffda82,White=0xf5f8ff,Dim=0xc0d0e6,Mint=0x63e1bf;
 static void Text(Graphics g,string s,int x,int y,int size,int color,int width,bool bold=true){
    using(var font=new Font("Segoe UI",size,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel))
    using(var brush=new SolidBrush(C(color))){
        if(g.MeasureString(s,font).Width>width && size>16){Text(g,s,x,y,size-1,color,width,bold);return;}
        g.DrawString(s,font,brush,x,y);
    }
 }
 static void Box(Graphics g,int x,int y,int w,int h,int color){
    using(var brush=new SolidBrush(C(color)))g.FillRectangle(brush,x,y,w,h);
 }
 static void Key(Graphics g,char k,int x,int y){
    using(var p=new Pen(C(k=='X'?0x89c8ff:k=='O'?0xff8887:k=='T'?Mint:k=='+'?0x849bb8:White),3.3f)){
        p.StartCap=p.EndCap=LineCap.Round;
        var state=g.Save();g.TranslateTransform(x,y);
        if(k=='O')g.DrawEllipse(p,-9,-9,18,18);
        else if(k=='X'){g.DrawLine(p,-8,-8,8,8);g.DrawLine(p,-8,8,8,-8);}
        else if(k=='S')g.DrawRectangle(p,-8,-8,16,16);
        else if(k=='T'){g.DrawPolygon(p,new Point[]{new Point(0,-10),new Point(10,8),new Point(-10,8)});}
        else if(k=='+'){p.Width=2;g.DrawLine(p,0,-5,0,5);g.DrawLine(p,-5,0,5,0);}
        else {
            g.RotateTransform(k=='8'?-90:k=='2'?90:k=='4'?180:k=='3'?45:0);
            g.DrawLine(p,-9,0,9,0);g.DrawLine(p,2,-7,9,0);g.DrawLine(p,2,7,9,0);
        }
        g.Restore(state);
    }
 }
 static void Column(Graphics g,int x,string data,string pad){
    string[] rows=data.Split('|');
    Text(g,rows[0],x+5,87,18,Gold,380);
    for(int i=1;i<rows.Length;i++){
        int y=117+(i-1)*42;
        string[] items=rows[i].Split('/');
        Box(g,x,y,376,40,i%2==1?0x1c304b:0x162740);
        string keys=items[1];
        int left=360-26*(keys.Length-1);
        bool cast=items[0].StartsWith("*") || rows[0]=="AFTER TRIANGLE";
        int indent=7;
        if(2*i<=pad.Length && pad[i*2-2]!='-'){
            Box(g,x+3,y+3,67,34,0x294460);
            Text(g,pad.Substring(i*2-2,1),x+7,y+5,20,Mint,23);
            Key(g,'+',x+32,y+20);
            Key(g,pad[i*2-1],x+54,y+20);
            indent=76;
        }
        Text(g,items[0].TrimStart('*'),x+indent,y+5,21,cast?Gold:White,left-indent-9);
        foreach(char k in keys){Key(g,k,x+left,y+20);left+=26;}
    }
 }
 public static void Bake(string dir){
    string[][] pages={
      new[]{"Swordsman","Triangle has no action here. Press the attack on the final direction.",
        "SKILLS|Bash/236+O|Magnum Break/236+X|Endure/22+X|Provoke/22+O",
        "FOLLOW-UPS & SPECIALS|Stun Bash on Bash hit/O|Tackle/66+O|Air thrust (male)/2+O",
        "Roll down, down-forward, forward for Bash. Tap Circle again as it hits."},
      new[]{"Archer","Use Triangle to refill your arrows. Arrow Shower also works in the air.",
        "SKILLS|Double Strafe/236+O|Charge Arrow/236+X|Arrow Shower/22+O|Concentration/22+X",
        "ARROW SUPPLY & MOVEMENT|Make arrows/T|Backstep/2+T",
        "For a double tap, release the direction between presses."},
      new[]{"Mage","Hold the shoulder button, then tap the face button or D-pad direction.",
        "NORMAL  /  AFTER TRIANGLE|Soul Strike/22+X|Fire Wall/22+O|*Fire Bolt/22+X|*Cold Bolt/22+O|*Lightning Bolt/236+X|*Napalm Beat/T",
        "AFTER TRIANGLE|Stone Curse/66+X|Energy Coat/66+O|Frost Diver/46+X|Fire Ball/46+O|Thunderstorm/236+O|Safety Wall/28+O",
        "Shortcuts include casting. For manual gold spells, start with Triangle."},
      new[]{"Acolyte","Shoulder shortcuts include casting. Use Triangle to cast manually.",
        "NORMAL|Pneuma/22+X|Teleport/22+O|Holy Light/236+O",
        "AFTER TRIANGLE|Heal/22+O|Blessing/22+X|Increase AGI/66+X|Decrease AGI/44+X|Angelus/236+O",
        "L + Circle casts Heal. For manual Heal, start casting before the two down taps."},
      new[]{"Thief","Tap Triangle to dodge. Enter the follow-up during the dodge.",
        "SKILLS|Steal/236+X|Envenom/236+O|Sand Attack/66+O|Stone Throw/22+O|Double Attack/22+T|Detoxify/22+X",
        "EVASION|Dodge/T|Hide/T|Backstep in dodge/4+T|Air dash/66",
        "Steal also works in the air. Check your learned skills and remaining SP."},
      new[]{"Merchant","Time Triangle against a hit to counter and collect coins.",
        "SKILLS & COUNTER|Pushcart/22+O|Mammonite/22+X|Loud Voice/236+O|Coin counter/T",
        "WITH A CART|Cart Revolution/22+O|Vending (male)/623+X|Vending (female)/22+T",
        "With a cart equipped, Cart Revolution replaces Pushcart. Keep coins handy."}
    };
    // Two characters per move, in guide order. Left column then right.
    string[] padLeft={"LXLOLSLT","LXLOLSLT","R8R6LXLOLSRX","R6R2LX","LSLXR8R6LOLT","LOLXLSLT"};
    string[] padRight={"","","RORSR4R2LTRT", "LOLSLTR4R8","R2R4","LO"};
    var prev=Directory.CreateDirectory(Path.Combine(dir,"../guide-pages"));
    using(var fs=File.Create(Path.Combine(dir,"guide.bgra")))
    for(int i=0;i<pages.Length;i++){
        string[] p=pages[i];
        using(var bmp=new Bitmap(800,448,PixelFormat.Format32bppArgb))
        using(var g=Graphics.FromImage(bmp)){
            g.Clear(C(0x0e1b30));g.SmoothingMode=SmoothingMode.AntiAlias;
            g.TextRenderingHint=TextRenderingHint.AntiAliasGridFit;
            Box(g,0,0,800,4,Mint);
            Text(g,p[0],15,7,34,White,380);
            Text(g,"FACING RIGHT",470,19,18,Dim,160);Key(g,'6',630,33);
            Text(g,"0"+(i+1)+"  /  06",683,14,23,Mint,117);
            Text(g,p[1],17,52,20,Dim,770,false);
            Column(g,16,p[2],padLeft[i]);Column(g,408,p[3],padRight[i]);
            Text(g,p[4],16,374,19,Dim,772,false);
            Box(g,0,408,800,40,0x213753);
            Text(g,"RIGHT STICK",16,415,18,Mint,146);
            Key(g,'4',169,428);Key(g,'6',196,428);
            Text(g,"Class",214,413,20,White,100);
            Key(g,'2',335,428);Text(g,"Close",352,413,20,White,90);
            Text(g,"START",506,415,18,Mint,82);Text(g,"Pause game",582,413,20,White,200);
            bmp.Save(Path.Combine(prev.FullName,p[0]+".png"),ImageFormat.Png);
            var bits=bmp.LockBits(new Rectangle(0,0,800,448),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
            byte[] data=new byte[800*448*4];Marshal.Copy(bits.Scan0,data,0,data.Length);bmp.UnlockBits(bits);
            fs.Write(data,0,data.Length);
        }
    }
 }
}
'@
[RboGuide]::Bake($PSScriptRoot)
