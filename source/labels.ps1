# Optional. Regenerate the packed title and frame skip text on Windows.
Add-Type -AssemblyName System.Drawing
$refs=if ($PSVersionTable.PSEdition -eq "Core") { "System.Drawing.Common","System.Drawing.Primitives","System.Private.Windows.Core","System.Private.Windows.GdiPlus","System.ComponentModel.Primitives" } else { "System.Drawing" }
Add-Type -ReferencedAssemblies $refs -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;
using System.Runtime.InteropServices;
public class RboLabels {
    public static void Bake(string file){
        var names=new[]{"Normal Mode","Arena Mode","Utility","View Ranking","Exit","Frame skip off","Frame skip on"};
        using(var bmp=new Bitmap(320,432,PixelFormat.Format32bppArgb))
        using(var g=Graphics.FromImage(bmp))
        using(var font=new FontFamily("Arial"))
        using(var stroke=new Pen(Color.FromArgb(255,20,29,58),4.5f)){
            stroke.LineJoin=LineJoin.Round;
            g.SmoothingMode=SmoothingMode.AntiAlias;
            for(int i=0;i<12;i++){
                bool active=i>=5 && i<10;
                int y=36*i;
                using(var p=new GraphicsPath()){
                    p.AddString(names[i>=10?i-5:i%5],font,(int)(FontStyle.Bold|FontStyle.Italic),
                        i>=10?21:active?29:26,Point.Empty,StringFormat.GenericTypographic);
                    var box=p.GetBounds();
                    var m=new Matrix();
                    m.Translate((320-box.Width)/2-box.X,y+17-box.Height/2-box.Y);
                    p.Transform(m);
                    if(active){
                        int l=(int)((320-box.Width)/2)-14;
                        foreach(int dir in new[]{1,-1}){
                            int x=dir==1?l:320-l;
                            p.AddPolygon(new[]{new Point(x,y+17),new Point(x-dir*12,y+8),
                                new Point(x-dir*9,y+17),new Point(x-dir*12,y+26)});
                        }
                    }
                    g.DrawPath(stroke,p);
                    using(var fill=new LinearGradientBrush(new Rectangle(0,y+7,320,20),
                        active?Color.FromArgb(255,255,246,143):Color.White,
                        active?Color.FromArgb(255,255,164,33):Color.FromArgb(255,195,222,254),90f)){
                        g.FillPath(fill,p);
                    }
                }
            }
            var data=bmp.LockBits(new Rectangle(0,0,320,432),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
            byte[] bytes=new byte[320*432*4];
            Marshal.Copy(data.Scan0,bytes,0,bytes.Length);
            bmp.UnlockBits(data);
            File.WriteAllBytes(file,bytes);
        }
    }
}
'@
[RboLabels]::Bake((Join-Path $PSScriptRoot "labels.bgra"))
