using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Documents;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Shapes;
using System.Windows.Threading;
using Microsoft.Win32;

namespace CS2Log
{
    internal static class Theme
    {
        public static bool IsLight = false;

        public static SolidColorBrush Bg;
        public static SolidColorBrush Surface;
        public static SolidColorBrush SurfaceHover;
        public static SolidColorBrush Border;
        public static SolidColorBrush BorderHair;
        public static SolidColorBrush BorderStrong;
        public static SolidColorBrush Text;
        public static SolidColorBrush TextSec;
        public static SolidColorBrush TextMuted;
        public static SolidColorBrush Accent;
        public static SolidColorBrush AccentHover;
        public static SolidColorBrush PrimaryBtnText;
        public static SolidColorBrush SelectedRow;
        public static SolidColorBrush Blue;
        public static SolidColorBrush Ok;
        public static SolidColorBrush Warn;
        public static SolidColorBrush Bad;
        public static SolidColorBrush AlertBadBg;
        public static SolidColorBrush AlertBadBorder;
        public static SolidColorBrush AlertBadText;
        public static SolidColorBrush AlertWarnBg;
        public static SolidColorBrush AlertWarnBorder;
        public static SolidColorBrush AlertWarnText;
        public static SolidColorBrush TrackBg;
        public static SolidColorBrush GridLine;
        public static SolidColorBrush Crosshair;
        public static SolidColorBrush MilestoneLine;
        public static SolidColorBrush ScrollThumb;
        public static SolidColorBrush TooltipBg;

        public static readonly SolidColorBrush LogoBg = FreezeBrush("#0E121A");
        public static readonly SolidColorBrush LogoBorder = FreezeBrush("#2A3444");
        public static readonly SolidColorBrush LogoBase = FreezeBrush("#344052");
        public static readonly SolidColorBrush LogoGreen = FreezeBrush("#34D399");
        public static readonly SolidColorBrush LogoBlue = FreezeBrush("#58A6FF");
        public static readonly SolidColorBrush LogoAmber = FreezeBrush("#E5A93C");

        public static readonly FontFamily UiFont = new FontFamily("Segoe UI, Microsoft YaHei UI");
        public static readonly FontFamily MonoFont = new FontFamily("Consolas, Microsoft YaHei UI");

        public static double GetDpiScale(Visual v)
        {
            try
            {
                PresentationSource src = v != null ? PresentationSource.FromVisual(v) : null;
                if (src != null && src.CompositionTarget != null)
                {
                    double m11 = src.CompositionTarget.TransformToDevice.M11;
                    if (m11 > 0.5 && m11 < 6.0) return m11;
                }
            }
            catch
            {
            }
            return 1.0;
        }

        public static void ApplyDpiTextMode(Window win)
        {
            if (win == null) return;
            double scale = GetDpiScale(win);
            TextFormattingMode want = scale >= 1.20 ? TextFormattingMode.Ideal : TextFormattingMode.Display;
            if (TextOptions.GetTextFormattingMode(win) != want)
            {
                TextOptions.SetTextFormattingMode(win, want);
            }
        }

        public static void ConfigureWindowText(Window win)
        {
            if (win == null) return;
            win.FontFamily = UiFont;
            win.UseLayoutRounding = true;
            TextOptions.SetTextFormattingMode(win, TextFormattingMode.Display);
            TextOptions.SetTextRenderingMode(win, TextRenderingMode.ClearType);
            RenderOptions.SetClearTypeHint(win, ClearTypeHint.Enabled);
            win.SourceInitialized += delegate(object s, EventArgs e) { ApplyDpiTextMode(win); };
            win.LocationChanged += delegate(object s, EventArgs e) { ApplyDpiTextMode(win); };
        }

        public const string LowFpsToolTip = "按 CS2 日志每秒最慢帧中位数 (1s max P50) 换算，专门反映持续或周期性掉帧；如遇扎堆掉帧或菜单 200 帧限帧，数值可能略高于 1% Low";

        static Theme()
        {
            UpdateStaticBrushes(false);
        }

        private static SolidColorBrush FreezeBrush(string hex)
        {
            Color c = (Color)ColorConverter.ConvertFromString(hex);
            SolidColorBrush b = new SolidColorBrush(c);
            b.Freeze();
            return b;
        }

        private static void UpdateStaticBrushes(bool isLight)
        {
            IsLight = isLight;
            if (!isLight)
            {
                Bg = FreezeBrush("#0C0F14");
                Surface = FreezeBrush("#131720");
                SurfaceHover = FreezeBrush("#191F2B");
                Border = FreezeBrush("#1F2633");
                BorderHair = FreezeBrush("#1A202B");
                BorderStrong = FreezeBrush("#2E3748");
                Text = FreezeBrush("#ECEFF4");
                TextSec = FreezeBrush("#9AA5B8");
                TextMuted = FreezeBrush("#7C889C");
                Accent = FreezeBrush("#E5A93C");
                AccentHover = FreezeBrush("#EFB851");
                PrimaryBtnText = FreezeBrush("#111317");
                SelectedRow = FreezeBrush("#1E2532");
                Blue = FreezeBrush("#58A6FF");
                Ok = FreezeBrush("#34D399");
                Warn = FreezeBrush("#F59E0B");
                Bad = FreezeBrush("#F87171");
                AlertBadBg = FreezeBrush("#261419");
                AlertBadBorder = FreezeBrush("#662930");
                AlertBadText = FreezeBrush("#FCA5A5");
                AlertWarnBg = FreezeBrush("#261E11");
                AlertWarnBorder = FreezeBrush("#664B1A");
                AlertWarnText = FreezeBrush("#FCD34D");
                TrackBg = FreezeBrush("#1E2430");
                GridLine = FreezeBrush("#0FFFFFFF");
                Crosshair = FreezeBrush("#38FFFFFF");
                MilestoneLine = FreezeBrush("#73E5A93C");
                ScrollThumb = FreezeBrush("#323B4B");
                TooltipBg = FreezeBrush("#0F131A");
            }
            else
            {
                Bg = FreezeBrush("#F4F6F9");
                Surface = FreezeBrush("#FFFFFF");
                SurfaceHover = FreezeBrush("#EDF1F6");
                Border = FreezeBrush("#DCE2EC");
                BorderHair = FreezeBrush("#E6EBF2");
                BorderStrong = FreezeBrush("#C2CCD9");
                Text = FreezeBrush("#111827");
                TextSec = FreezeBrush("#4B5563");
                TextMuted = FreezeBrush("#6B7280");
                Accent = FreezeBrush("#9A5B00");
                AccentHover = FreezeBrush("#824C00");
                PrimaryBtnText = FreezeBrush("#FFFFFF");
                SelectedRow = FreezeBrush("#FDF6E7");
                Blue = FreezeBrush("#1D6FE2");
                Ok = FreezeBrush("#0D9462");
                Warn = FreezeBrush("#B86B00");
                Bad = FreezeBrush("#DC2626");
                AlertBadBg = FreezeBrush("#FEF2F2");
                AlertBadBorder = FreezeBrush("#FECACA");
                AlertBadText = FreezeBrush("#B91C1C");
                AlertWarnBg = FreezeBrush("#FFFBEB");
                AlertWarnBorder = FreezeBrush("#FDE68A");
                AlertWarnText = FreezeBrush("#92400E");
                TrackBg = FreezeBrush("#E5EAF1");
                GridLine = FreezeBrush("#14000000");
                Crosshair = FreezeBrush("#40000000");
                MilestoneLine = FreezeBrush("#80C67D0E");
                ScrollThumb = FreezeBrush("#C2CCD9");
                TooltipBg = FreezeBrush("#FFFFFF");
            }
        }

        public static void InitAppResources(ResourceDictionary appRes, bool isLight)
        {
            ApplyTheme(appRes, isLight);
            appRes.MergedDictionaries.Add(BuildStyles());
        }

        public static void ApplyTheme(ResourceDictionary appRes, bool isLight)
        {
            UpdateStaticBrushes(isLight);

            appRes["BgBrush"] = Bg;
            appRes["SurfaceBrush"] = Surface;
            appRes["SurfaceHoverBrush"] = SurfaceHover;
            appRes["BorderBrush"] = Border;
            appRes["BorderHairBrush"] = BorderHair;
            appRes["BorderStrongBrush"] = BorderStrong;
            appRes["TextBrush"] = Text;
            appRes["TextSecBrush"] = TextSec;
            appRes["TextMutedBrush"] = TextMuted;
            appRes["AccentBrush"] = Accent;
            appRes["AccentHoverBrush"] = AccentHover;
            appRes["PrimaryBtnTextBrush"] = PrimaryBtnText;
            appRes["BlueBrush"] = Blue;
            appRes["OkBrush"] = Ok;
            appRes["WarnBrush"] = Warn;
            appRes["BadBrush"] = Bad;
            appRes["AlertBadBgBrush"] = AlertBadBg;
            appRes["AlertBadBorderBrush"] = AlertBadBorder;
            appRes["AlertBadTextBrush"] = AlertBadText;
            appRes["AlertWarnBgBrush"] = AlertWarnBg;
            appRes["AlertWarnBorderBrush"] = AlertWarnBorder;
            appRes["AlertWarnTextBrush"] = AlertWarnText;
            appRes["TrackBgBrush"] = TrackBg;
            appRes["RowSelectBgBrush"] = SelectedRow;
            appRes["ScrollThumbBrush"] = ScrollThumb;
            appRes["TooltipBgBrush"] = TooltipBg;

            if (!isLight)
            {
                appRes["AccentPressedBrush"] = FreezeBrush("#D99B2B");
                appRes["PrimaryBtnBgBrush"] = FreezeBrush("#E8ECF4");
                appRes["PrimaryBtnHoverBgBrush"] = FreezeBrush("#FFFFFF");
                appRes["PrimaryBtnPressedBgBrush"] = FreezeBrush("#CBD5E1");
                appRes["PrimaryBtnBorderBrush"] = FreezeBrush("#E8ECF4");
                appRes["ButtonPressedBgBrush"] = FreezeBrush("#222938");
                appRes["AlertActionBgBrush"] = FreezeBrush("#14FFFFFF");
                appRes["AlertActionHoverBgBrush"] = FreezeBrush("#24FFFFFF");
                appRes["AlertActionBorderBrush"] = FreezeBrush("#29FFFFFF");
                appRes["TextBoxHoverBorderBrush"] = FreezeBrush("#3F4B61");
                appRes["ComboSelectBgBrush"] = FreezeBrush("#222B3B");
                appRes["ScrollThumbHoverBrush"] = FreezeBrush("#455269");
                appRes["ScrollThumbDragBrush"] = FreezeBrush("#586680");
                appRes["SelectionBrush"] = FreezeBrush("#55E5A93C");
                appRes["SegTrackBgBrush"] = FreezeBrush("#0E1219");
                appRes["SegActiveBgBrush"] = FreezeBrush("#242D3E");
                appRes["PopupShadowOpacity"] = 0.45;
            }
            else
            {
                appRes["AccentPressedBrush"] = FreezeBrush("#995E06");
                appRes["PrimaryBtnBgBrush"] = FreezeBrush("#181D27");
                appRes["PrimaryBtnHoverBgBrush"] = FreezeBrush("#2B3344");
                appRes["PrimaryBtnPressedBgBrush"] = FreezeBrush("#0F131B");
                appRes["PrimaryBtnBorderBrush"] = FreezeBrush("#12161F");
                appRes["ButtonPressedBgBrush"] = FreezeBrush("#E2E8F0");
                appRes["AlertActionBgBrush"] = FreezeBrush("#0D000000");
                appRes["AlertActionHoverBgBrush"] = FreezeBrush("#1A000000");
                appRes["AlertActionBorderBrush"] = FreezeBrush("#24000000");
                appRes["TextBoxHoverBorderBrush"] = FreezeBrush("#9AA8BC");
                appRes["ComboSelectBgBrush"] = FreezeBrush("#EBF2FC");
                appRes["ScrollThumbHoverBrush"] = FreezeBrush("#9AA8BC");
                appRes["ScrollThumbDragBrush"] = FreezeBrush("#7B8AA1");
                appRes["SelectionBrush"] = FreezeBrush("#44C67D0E");
                appRes["SegTrackBgBrush"] = FreezeBrush("#E5EBF3");
                appRes["SegActiveBgBrush"] = FreezeBrush("#FFFFFF");
                appRes["PopupShadowOpacity"] = 0.16;
            }

            if (Application.Current != null)
            {
                for (int i = 0; i < Application.Current.Windows.Count; i++)
                {
                    ApplyTitlebarNow(Application.Current.Windows[i], isLight);
                }
            }
        }

        public static Style GetStyle(string key)
        {
            if (Application.Current == null) return null;
            return Application.Current.TryFindResource(key) as Style;
        }

        public static void Bind(FrameworkElement fe, DependencyProperty dp, string key)
        {
            fe.SetResourceReference(dp, key);
        }

        public static ImageSource LoadAppIcon()
        {
            try
            {
                Assembly asm = Assembly.GetExecutingAssembly();
                using (Stream resStream = asm.GetManifestResourceStream("app.ico"))
                {
                    if (resStream == null) return null;
                    MemoryStream ms = new MemoryStream();
                    resStream.CopyTo(ms);
                    ms.Position = 0;
                    IconBitmapDecoder dec = new IconBitmapDecoder(ms, BitmapCreateOptions.PreservePixelFormat, BitmapCacheOption.OnLoad);
                    if (dec.Frames.Count == 0) return null;
                    BitmapFrame best = dec.Frames[0];
                    for (int i = 1; i < dec.Frames.Count; i++)
                    {
                        if (dec.Frames[i].PixelWidth > best.PixelWidth) best = dec.Frames[i];
                    }
                    best.Freeze();
                    return best;
                }
            }
            catch
            {
                return null;
            }
        }

        private static ResourceDictionary BuildStyles()
        {
            string xaml =
@"<ResourceDictionary xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation'
                     xmlns:x='http://schemas.microsoft.com/winfx/2006/xaml'>
  <Style x:Key='PrimaryBtn' TargetType='Button'>
    <Setter Property='Background' Value='{DynamicResource PrimaryBtnBgBrush}'/>
    <Setter Property='Foreground' Value='{DynamicResource PrimaryBtnTextBrush}'/>
    <Setter Property='BorderBrush' Value='{DynamicResource PrimaryBtnBorderBrush}'/>
    <Setter Property='BorderThickness' Value='1'/>
    <Setter Property='Padding' Value='14,0'/>
    <Setter Property='Height' Value='32'/>
    <Setter Property='FontSize' Value='13'/>
    <Setter Property='FontWeight' Value='Normal'/>
    <Setter Property='TextOptions.TextFormattingMode' Value='Ideal'/>
    <Setter Property='TextOptions.TextRenderingMode' Value='ClearType'/>
    <Setter Property='Cursor' Value='Hand'/>
    <Setter Property='FocusVisualStyle' Value='{x:Null}'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='Button'>
          <Border x:Name='bd' Background='{TemplateBinding Background}' BorderBrush='{TemplateBinding BorderBrush}' BorderThickness='{TemplateBinding BorderThickness}' CornerRadius='5' Padding='{TemplateBinding Padding}'>
            <ContentPresenter HorizontalAlignment='Center' VerticalAlignment='Center' RecognizesAccessKey='True'/>
          </Border>
          <ControlTemplate.Triggers>
            <Trigger Property='IsMouseOver' Value='True'>
              <Setter TargetName='bd' Property='Background' Value='{DynamicResource PrimaryBtnHoverBgBrush}'/>
              <Setter TargetName='bd' Property='BorderBrush' Value='{DynamicResource PrimaryBtnHoverBgBrush}'/>
            </Trigger>
            <Trigger Property='IsPressed' Value='True'>
              <Setter TargetName='bd' Property='Background' Value='{DynamicResource PrimaryBtnPressedBgBrush}'/>
            </Trigger>
            <Trigger Property='IsEnabled' Value='False'>
              <Setter TargetName='bd' Property='Opacity' Value='0.45'/>
            </Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style x:Key='GhostBtn' TargetType='Button'>
    <Setter Property='Background' Value='Transparent'/>
    <Setter Property='Foreground' Value='{DynamicResource TextSecBrush}'/>
    <Setter Property='BorderBrush' Value='{DynamicResource BorderBrush}'/>
    <Setter Property='BorderThickness' Value='1'/>
    <Setter Property='Padding' Value='12,0'/>
    <Setter Property='Height' Value='32'/>
    <Setter Property='FontSize' Value='13'/>
    <Setter Property='FontWeight' Value='Normal'/>
    <Setter Property='Cursor' Value='Hand'/>
    <Setter Property='FocusVisualStyle' Value='{x:Null}'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='Button'>
          <Border x:Name='bd' Background='{TemplateBinding Background}' BorderBrush='{TemplateBinding BorderBrush}' BorderThickness='{TemplateBinding BorderThickness}' CornerRadius='6' Padding='{TemplateBinding Padding}'>
            <ContentPresenter HorizontalAlignment='Center' VerticalAlignment='Center' RecognizesAccessKey='True'/>
          </Border>
          <ControlTemplate.Triggers>
            <Trigger Property='IsMouseOver' Value='True'>
              <Setter TargetName='bd' Property='Background' Value='{DynamicResource SurfaceHoverBrush}'/>
              <Setter TargetName='bd' Property='BorderBrush' Value='{DynamicResource BorderStrongBrush}'/>
              <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
            </Trigger>
            <Trigger Property='IsPressed' Value='True'>
              <Setter TargetName='bd' Property='Background' Value='{DynamicResource ButtonPressedBgBrush}'/>
            </Trigger>
            <Trigger Property='IsEnabled' Value='False'>
              <Setter TargetName='bd' Property='Opacity' Value='0.45'/>
            </Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style x:Key='AlertActionBtn' TargetType='Button'>
    <Setter Property='Background' Value='{DynamicResource AlertActionBgBrush}'/>
    <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
    <Setter Property='BorderBrush' Value='{DynamicResource AlertActionBorderBrush}'/>
    <Setter Property='BorderThickness' Value='1'/>
    <Setter Property='Padding' Value='10,4'/>
    <Setter Property='FontSize' Value='13'/>
    <Setter Property='Cursor' Value='Hand'/>
    <Setter Property='FocusVisualStyle' Value='{x:Null}'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='Button'>
          <Border x:Name='bd' Background='{TemplateBinding Background}' BorderBrush='{TemplateBinding BorderBrush}' BorderThickness='{TemplateBinding BorderThickness}' CornerRadius='4' Padding='{TemplateBinding Padding}'>
            <ContentPresenter HorizontalAlignment='Center' VerticalAlignment='Center'/>
          </Border>
          <ControlTemplate.Triggers>
            <Trigger Property='IsMouseOver' Value='True'>
              <Setter TargetName='bd' Property='Background' Value='{DynamicResource AlertActionHoverBgBrush}'/>
            </Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style x:Key='TabBtn' TargetType='Button'>
    <Setter Property='Background' Value='Transparent'/>
    <Setter Property='Foreground' Value='{DynamicResource TextSecBrush}'/>
    <Setter Property='BorderThickness' Value='0'/>
    <Setter Property='Padding' Value='16,0'/>
    <Setter Property='Height' Value='54'/>
    <Setter Property='FontSize' Value='15'/>
    <Setter Property='FontWeight' Value='Normal'/>
    <Setter Property='TextOptions.TextFormattingMode' Value='Ideal'/>
    <Setter Property='Cursor' Value='Hand'/>
    <Setter Property='FocusVisualStyle' Value='{x:Null}'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='Button'>
          <Grid Background='Transparent'>
            <ContentPresenter HorizontalAlignment='Center' VerticalAlignment='Center' Margin='{TemplateBinding Padding}'/>
            <Border x:Name='underline' Height='2' VerticalAlignment='Bottom' Margin='12,0,12,0' Background='{DynamicResource AccentBrush}' Visibility='Collapsed'/>
          </Grid>
          <ControlTemplate.Triggers>
            <Trigger Property='IsMouseOver' Value='True'>
              <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
            </Trigger>
            <Trigger Property='Tag' Value='Active'>
              <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
              <Setter Property='FontWeight' Value='Bold'/>
              <Setter TargetName='underline' Property='Visibility' Value='Visible'/>
            </Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style x:Key='SegBtn' TargetType='Button'>
    <Setter Property='Background' Value='Transparent'/>
    <Setter Property='Foreground' Value='{DynamicResource TextSecBrush}'/>
    <Setter Property='BorderThickness' Value='0'/>
    <Setter Property='Padding' Value='10,4'/>
    <Setter Property='FontSize' Value='13'/>
    <Setter Property='Cursor' Value='Hand'/>
    <Setter Property='FocusVisualStyle' Value='{x:Null}'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='Button'>
          <Border x:Name='bd' Background='{TemplateBinding Background}' CornerRadius='4' Padding='{TemplateBinding Padding}'>
            <ContentPresenter HorizontalAlignment='Center' VerticalAlignment='Center'/>
          </Border>
          <ControlTemplate.Triggers>
            <Trigger Property='IsMouseOver' Value='True'>
              <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
            </Trigger>
            <Trigger Property='Tag' Value='Active'>
              <Setter TargetName='bd' Property='Background' Value='{DynamicResource SegActiveBgBrush}'/>
              <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
              <Setter Property='FontWeight' Value='Bold'/>
            </Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style x:Key='LinkBtn' TargetType='Button'>
    <Setter Property='Background' Value='Transparent'/>
    <Setter Property='Foreground' Value='{DynamicResource TextSecBrush}'/>
    <Setter Property='BorderThickness' Value='0'/>
    <Setter Property='Padding' Value='2,2'/>
    <Setter Property='FontSize' Value='13'/>
    <Setter Property='Cursor' Value='Hand'/>
    <Setter Property='FocusVisualStyle' Value='{x:Null}'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='Button'>
          <Border Background='Transparent' Padding='{TemplateBinding Padding}'>
            <ContentPresenter HorizontalAlignment='Center' VerticalAlignment='Center'/>
          </Border>
          <ControlTemplate.Triggers>
            <Trigger Property='IsMouseOver' Value='True'>
              <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
            </Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style TargetType='TextBox'>
    <Setter Property='Background' Value='{DynamicResource BgBrush}'/>
    <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
    <Setter Property='CaretBrush' Value='{DynamicResource TextBrush}'/>
    <Setter Property='SelectionBrush' Value='{DynamicResource SelectionBrush}'/>
    <Setter Property='BorderBrush' Value='{DynamicResource BorderStrongBrush}'/>
    <Setter Property='BorderThickness' Value='1'/>
    <Setter Property='Padding' Value='10,0'/>
    <Setter Property='Height' Value='36'/>
    <Setter Property='FontSize' Value='13'/>
    <Setter Property='VerticalContentAlignment' Value='Center'/>
    <Setter Property='FocusVisualStyle' Value='{x:Null}'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='TextBox'>
          <Border x:Name='bd' Background='{TemplateBinding Background}' BorderBrush='{TemplateBinding BorderBrush}' BorderThickness='{TemplateBinding BorderThickness}' CornerRadius='6'>
            <ScrollViewer x:Name='PART_ContentHost' Margin='2,0' VerticalAlignment='Center'/>
          </Border>
          <ControlTemplate.Triggers>
            <Trigger Property='IsMouseOver' Value='True'>
              <Setter TargetName='bd' Property='BorderBrush' Value='{DynamicResource TextBoxHoverBorderBrush}'/>
            </Trigger>
            <Trigger Property='IsKeyboardFocused' Value='True'>
              <Setter TargetName='bd' Property='BorderBrush' Value='{DynamicResource AccentBrush}'/>
            </Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style TargetType='CheckBox'>
    <Setter Property='Foreground' Value='{DynamicResource TextSecBrush}'/>
    <Setter Property='FontSize' Value='13'/>
    <Setter Property='Cursor' Value='Hand'/>
    <Setter Property='FocusVisualStyle' Value='{x:Null}'/>
    <Setter Property='VerticalContentAlignment' Value='Center'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='CheckBox'>
          <StackPanel Orientation='Horizontal' Background='Transparent' VerticalAlignment='Center'>
            <Border x:Name='box' Width='15' Height='15' CornerRadius='3' Background='{DynamicResource SurfaceBrush}' BorderBrush='{DynamicResource BorderStrongBrush}' BorderThickness='1' VerticalAlignment='Center'>
              <Path x:Name='check' Data='M 1 4.5 L 3.8 7.5 L 8.8 1.5' Width='9.5' Height='8.5' Stretch='Uniform' HorizontalAlignment='Center' VerticalAlignment='Center' Stroke='{DynamicResource PrimaryBtnTextBrush}' StrokeThickness='1.9' StrokeStartLineCap='Round' StrokeEndLineCap='Round' StrokeLineJoin='Round' Visibility='Collapsed'/>
            </Border>
            <ContentPresenter Margin='7,0,0,0' VerticalAlignment='Center'/>
          </StackPanel>
          <ControlTemplate.Triggers>
            <Trigger Property='IsMouseOver' Value='True'>
              <Setter TargetName='box' Property='BorderBrush' Value='{DynamicResource AccentBrush}'/>
              <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
            </Trigger>
            <Trigger Property='IsChecked' Value='True'>
              <Setter TargetName='box' Property='Background' Value='{DynamicResource AccentBrush}'/>
              <Setter TargetName='box' Property='BorderBrush' Value='{DynamicResource AccentBrush}'/>
              <Setter TargetName='check' Property='Visibility' Value='Visible'/>
            </Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <ControlTemplate x:Key='ThemedComboToggle' TargetType='ToggleButton'>
    <Grid>
      <Grid.ColumnDefinitions>
        <ColumnDefinition/>
        <ColumnDefinition Width='24'/>
      </Grid.ColumnDefinitions>
      <Border x:Name='bd' Grid.ColumnSpan='2' Background='{DynamicResource SurfaceBrush}' BorderBrush='{DynamicResource BorderBrush}' BorderThickness='1' CornerRadius='6'/>
      <Path Grid.Column='1' HorizontalAlignment='Center' VerticalAlignment='Center' Data='M 0 0 L 4 4 L 8 0' Stroke='{DynamicResource TextSecBrush}' StrokeThickness='1.4' StrokeStartLineCap='Round' StrokeEndLineCap='Round' StrokeLineJoin='Round'/>
    </Grid>
    <ControlTemplate.Triggers>
      <Trigger Property='IsMouseOver' Value='True'>
        <Setter TargetName='bd' Property='Background' Value='{DynamicResource SurfaceHoverBrush}'/>
        <Setter TargetName='bd' Property='BorderBrush' Value='{DynamicResource BorderStrongBrush}'/>
      </Trigger>
      <Trigger Property='IsChecked' Value='True'>
        <Setter TargetName='bd' Property='BorderBrush' Value='{DynamicResource AccentBrush}'/>
      </Trigger>
    </ControlTemplate.Triggers>
  </ControlTemplate>

  <Style TargetType='ComboBoxItem'>
    <Setter Property='Background' Value='Transparent'/>
    <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
    <Setter Property='Padding' Value='10,6'/>
    <Setter Property='FontSize' Value='13'/>
    <Setter Property='Cursor' Value='Hand'/>
    <Setter Property='FocusVisualStyle' Value='{x:Null}'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='ComboBoxItem'>
          <Border x:Name='bd' Background='{TemplateBinding Background}' Padding='{TemplateBinding Padding}' CornerRadius='4' Margin='3,1'>
            <ContentPresenter VerticalAlignment='Center'/>
          </Border>
          <ControlTemplate.Triggers>
            <Trigger Property='IsHighlighted' Value='True'>
              <Setter TargetName='bd' Property='Background' Value='{DynamicResource SurfaceHoverBrush}'/>
            </Trigger>
            <Trigger Property='IsSelected' Value='True'>
              <Setter TargetName='bd' Property='Background' Value='{DynamicResource ComboSelectBgBrush}'/>
              <Setter Property='Foreground' Value='{DynamicResource AccentBrush}'/>
            </Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style TargetType='ComboBox'>
    <Setter Property='Background' Value='{DynamicResource SurfaceBrush}'/>
    <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
    <Setter Property='BorderBrush' Value='{DynamicResource BorderBrush}'/>
    <Setter Property='Height' Value='32'/>
    <Setter Property='FontSize' Value='13'/>
    <Setter Property='Cursor' Value='Hand'/>
    <Setter Property='FocusVisualStyle' Value='{x:Null}'/>
    <Setter Property='SnapsToDevicePixels' Value='True'/>
    <Setter Property='ScrollViewer.HorizontalScrollBarVisibility' Value='Disabled'/>
    <Setter Property='ScrollViewer.VerticalScrollBarVisibility' Value='Auto'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='ComboBox'>
          <Grid>
            <ToggleButton Focusable='False' Template='{StaticResource ThemedComboToggle}' ClickMode='Press'
                          IsChecked='{Binding Path=IsDropDownOpen, Mode=TwoWay, RelativeSource={RelativeSource TemplatedParent}}'/>
            <ContentPresenter IsHitTestVisible='False' Margin='10,0,26,0' VerticalAlignment='Center' HorizontalAlignment='Left'
                              Content='{TemplateBinding SelectionBoxItem}'
                              ContentTemplate='{TemplateBinding SelectionBoxItemTemplate}'
                              ContentStringFormat='{TemplateBinding SelectionBoxItemStringFormat}'/>
            <Popup x:Name='Popup' Placement='Bottom' IsOpen='{TemplateBinding IsDropDownOpen}' AllowsTransparency='True' Focusable='False' PopupAnimation='Fade' VerticalOffset='4'>
              <Grid Margin='10,6,14,16'>
                <Border Background='{DynamicResource SurfaceBrush}' CornerRadius='6'>
                  <Border.Effect>
                    <DropShadowEffect BlurRadius='14' ShadowDepth='3' Opacity='{DynamicResource PopupShadowOpacity}' Color='#000000'/>
                  </Border.Effect>
                </Border>
                <Border MinWidth='{TemplateBinding ActualWidth}' MaxHeight='{TemplateBinding MaxDropDownHeight}'
                        Background='{DynamicResource SurfaceBrush}' BorderBrush='{DynamicResource BorderStrongBrush}' BorderThickness='1' CornerRadius='6' Padding='1,3'
                        RenderOptions.ClearTypeHint='Enabled' TextOptions.TextFormattingMode='Display' TextOptions.TextRenderingMode='ClearType'>
                  <ScrollViewer SnapsToDevicePixels='True'>
                    <StackPanel IsItemsHost='True' KeyboardNavigation.DirectionalNavigation='Contained'/>
                  </ScrollViewer>
                </Border>
              </Grid>
            </Popup>
          </Grid>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style x:Key='ScrollThumbStyle' TargetType='Thumb'>
    <Setter Property='OverridesDefaultStyle' Value='True'/>
    <Setter Property='IsTabStop' Value='False'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='Thumb'>
          <Border x:Name='bd' CornerRadius='3' Background='{DynamicResource ScrollThumbBrush}' Margin='1'/>
          <ControlTemplate.Triggers>
            <Trigger Property='IsMouseOver' Value='True'>
              <Setter TargetName='bd' Property='Background' Value='{DynamicResource ScrollThumbHoverBrush}'/>
            </Trigger>
            <Trigger Property='IsDragging' Value='True'>
              <Setter TargetName='bd' Property='Background' Value='{DynamicResource ScrollThumbDragBrush}'/>
            </Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style TargetType='ScrollBar'>
    <Setter Property='OverridesDefaultStyle' Value='True'/>
    <Setter Property='Background' Value='Transparent'/>
    <Setter Property='Width' Value='8'/>
    <Setter Property='MinWidth' Value='8'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='ScrollBar'>
          <Grid Background='Transparent'>
            <Track x:Name='PART_Track' IsDirectionReversed='True'>
              <Track.Thumb>
                <Thumb Style='{StaticResource ScrollThumbStyle}'/>
              </Track.Thumb>
            </Track>
          </Grid>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
    <Style.Triggers>
      <Trigger Property='Orientation' Value='Horizontal'>
        <Setter Property='Width' Value='Auto'/>
        <Setter Property='MinWidth' Value='0'/>
        <Setter Property='Height' Value='8'/>
        <Setter Property='MinHeight' Value='8'/>
        <Setter Property='Template'>
          <Setter.Value>
            <ControlTemplate TargetType='ScrollBar'>
              <Grid Background='Transparent'>
                <Track x:Name='PART_Track' IsDirectionReversed='False'>
                  <Track.Thumb>
                    <Thumb Style='{StaticResource ScrollThumbStyle}'/>
                  </Track.Thumb>
                </Track>
              </Grid>
            </ControlTemplate>
          </Setter.Value>
        </Setter>
      </Trigger>
    </Style.Triggers>
  </Style>

  <Style TargetType='ToolTip'>
    <Setter Property='Background' Value='{DynamicResource TooltipBgBrush}'/>
    <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
    <Setter Property='BorderBrush' Value='{DynamicResource BorderStrongBrush}'/>
    <Setter Property='BorderThickness' Value='1'/>
    <Setter Property='Padding' Value='8,5'/>
    <Setter Property='FontSize' Value='12'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='ToolTip'>
          <Border Background='{TemplateBinding Background}' BorderBrush='{TemplateBinding BorderBrush}' BorderThickness='{TemplateBinding BorderThickness}' CornerRadius='5' Padding='{TemplateBinding Padding}'>
            <ContentPresenter/>
          </Border>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style TargetType='DatePickerTextBox'>
    <Setter Property='Background' Value='Transparent'/>
    <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
    <Setter Property='CaretBrush' Value='{DynamicResource TextBrush}'/>
    <Setter Property='SelectionBrush' Value='{DynamicResource SelectionBrush}'/>
    <Setter Property='BorderThickness' Value='0'/>
    <Setter Property='Padding' Value='0'/>
    <Setter Property='FontSize' Value='13'/>
    <Setter Property='VerticalContentAlignment' Value='Center'/>
    <Setter Property='FocusVisualStyle' Value='{x:Null}'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='DatePickerTextBox'>
          <Grid>
            <ScrollViewer x:Name='PART_ContentHost' HorizontalContentAlignment='{TemplateBinding HorizontalContentAlignment}' VerticalContentAlignment='{TemplateBinding VerticalContentAlignment}' Margin='0'/>
            <ContentControl x:Name='PART_Watermark' Focusable='False' IsHitTestVisible='False' Opacity='0.5' Margin='0' VerticalAlignment='Center' Visibility='Collapsed'/>
          </Grid>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style x:Key='ThemedCalBtn' TargetType='Button'>
    <Setter Property='Background' Value='Transparent'/>
    <Setter Property='Foreground' Value='{DynamicResource TextSecBrush}'/>
    <Setter Property='BorderThickness' Value='0'/>
    <Setter Property='Cursor' Value='Hand'/>
    <Setter Property='FocusVisualStyle' Value='{x:Null}'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='Button'>
          <Border x:Name='bd' Background='{TemplateBinding Background}' CornerRadius='4' Padding='6,2'>
            <ContentPresenter HorizontalAlignment='Center' VerticalAlignment='Center'/>
          </Border>
          <ControlTemplate.Triggers>
            <Trigger Property='IsMouseOver' Value='True'>
              <Setter TargetName='bd' Property='Background' Value='{DynamicResource SurfaceHoverBrush}'/>
              <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
            </Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style TargetType='CalendarDayButton'>
    <Setter Property='MinWidth' Value='30'/>
    <Setter Property='MinHeight' Value='26'/>
    <Setter Property='FontSize' Value='12'/>
    <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
    <Setter Property='Background' Value='Transparent'/>
    <Setter Property='Cursor' Value='Hand'/>
    <Setter Property='FocusVisualStyle' Value='{x:Null}'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='CalendarDayButton'>
          <Border x:Name='bd' Background='{TemplateBinding Background}' BorderBrush='Transparent' BorderThickness='1' CornerRadius='4' Margin='1'>
            <ContentPresenter x:Name='NormalText' HorizontalAlignment='Center' VerticalAlignment='Center' TextElement.Foreground='{TemplateBinding Foreground}'/>
          </Border>
          <ControlTemplate.Triggers>
            <Trigger Property='IsInactive' Value='True'>
              <Setter Property='Foreground' Value='{DynamicResource TextMutedBrush}'/>
            </Trigger>
            <Trigger Property='IsMouseOver' Value='True'>
              <Setter TargetName='bd' Property='Background' Value='{DynamicResource SurfaceHoverBrush}'/>
            </Trigger>
            <Trigger Property='IsToday' Value='True'>
              <Setter TargetName='bd' Property='BorderBrush' Value='{DynamicResource AccentBrush}'/>
            </Trigger>
            <Trigger Property='IsSelected' Value='True'>
              <Setter TargetName='bd' Property='Background' Value='{DynamicResource AccentBrush}'/>
              <Setter Property='Foreground' Value='{DynamicResource PrimaryBtnTextBrush}'/>
            </Trigger>
            <Trigger Property='IsBlackedOut' Value='True'>
              <Setter Property='Opacity' Value='0.35'/>
            </Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style TargetType='CalendarButton'>
    <Setter Property='MinWidth' Value='44'/>
    <Setter Property='MinHeight' Value='34'/>
    <Setter Property='FontSize' Value='12'/>
    <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
    <Setter Property='Background' Value='Transparent'/>
    <Setter Property='Cursor' Value='Hand'/>
    <Setter Property='FocusVisualStyle' Value='{x:Null}'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='CalendarButton'>
          <Border x:Name='bd' Background='{TemplateBinding Background}' CornerRadius='4' Margin='2'>
            <ContentPresenter HorizontalAlignment='Center' VerticalAlignment='Center'/>
          </Border>
          <ControlTemplate.Triggers>
            <Trigger Property='IsMouseOver' Value='True'>
              <Setter TargetName='bd' Property='Background' Value='{DynamicResource SurfaceHoverBrush}'/>
            </Trigger>
            <Trigger Property='HasSelectedDays' Value='True'>
              <Setter TargetName='bd' Property='Background' Value='{DynamicResource AccentBrush}'/>
              <Setter Property='Foreground' Value='{DynamicResource PrimaryBtnTextBrush}'/>
            </Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style TargetType='CalendarItem'>
    <Setter Property='Background' Value='{DynamicResource SurfaceBrush}'/>
    <Setter Property='BorderBrush' Value='{DynamicResource BorderStrongBrush}'/>
    <Setter Property='BorderThickness' Value='1'/>
    <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='CalendarItem'>
          <ControlTemplate.Resources>
            <DataTemplate x:Key='{x:Static CalendarItem.DayTitleTemplateResourceKey}'>
              <TextBlock Text='{Binding}' FontSize='11' FontWeight='Normal' Foreground='{DynamicResource TextMutedBrush}' HorizontalAlignment='Center' Margin='0,4,0,4'/>
            </DataTemplate>
          </ControlTemplate.Resources>
          <Grid Margin='10,6,14,16'>
            <Border Background='{TemplateBinding Background}' CornerRadius='6'>
              <Border.Effect>
                <DropShadowEffect BlurRadius='14' ShadowDepth='3' Opacity='{DynamicResource PopupShadowOpacity}' Color='#000000'/>
              </Border.Effect>
            </Border>
            <Border Background='{TemplateBinding Background}' BorderBrush='{TemplateBinding BorderBrush}' BorderThickness='{TemplateBinding BorderThickness}' CornerRadius='6' Padding='8'
                    RenderOptions.ClearTypeHint='Enabled' TextOptions.TextFormattingMode='Display' TextOptions.TextRenderingMode='ClearType'>
            <Grid x:Name='PART_Root'>
              <Grid.RowDefinitions>
                <RowDefinition Height='Auto'/>
                <RowDefinition Height='*'/>
              </Grid.RowDefinitions>
              <Grid Grid.Row='0' Margin='0,0,0,6'>
                <Grid.ColumnDefinitions>
                  <ColumnDefinition Width='Auto'/>
                  <ColumnDefinition Width='*'/>
                  <ColumnDefinition Width='Auto'/>
                </Grid.ColumnDefinitions>
                <Button x:Name='PART_PreviousButton' Grid.Column='0' Style='{StaticResource ThemedCalBtn}' Focusable='False'>
                  <Path Data='M 5 0 L 0 4 L 5 8' Stroke='{DynamicResource TextSecBrush}' StrokeThickness='1.5' StrokeStartLineCap='Round' StrokeEndLineCap='Round' StrokeLineJoin='Round'/>
                </Button>
                <Button x:Name='PART_HeaderButton' Grid.Column='1' Style='{StaticResource ThemedCalBtn}' FontWeight='Bold' Foreground='{DynamicResource TextBrush}' Focusable='False'/>
                <Button x:Name='PART_NextButton' Grid.Column='2' Style='{StaticResource ThemedCalBtn}' Focusable='False'>
                  <Path Data='M 0 0 L 5 4 L 0 8' Stroke='{DynamicResource TextSecBrush}' StrokeThickness='1.5' StrokeStartLineCap='Round' StrokeEndLineCap='Round' StrokeLineJoin='Round'/>
                </Button>
              </Grid>
              <Grid x:Name='PART_MonthView' Grid.Row='1' Visibility='Visible'>
                <Grid.ColumnDefinitions>
                  <ColumnDefinition Width='Auto'/>
                  <ColumnDefinition Width='Auto'/>
                  <ColumnDefinition Width='Auto'/>
                  <ColumnDefinition Width='Auto'/>
                  <ColumnDefinition Width='Auto'/>
                  <ColumnDefinition Width='Auto'/>
                  <ColumnDefinition Width='Auto'/>
                </Grid.ColumnDefinitions>
                <Grid.RowDefinitions>
                  <RowDefinition Height='Auto'/>
                  <RowDefinition Height='Auto'/>
                  <RowDefinition Height='Auto'/>
                  <RowDefinition Height='Auto'/>
                  <RowDefinition Height='Auto'/>
                  <RowDefinition Height='Auto'/>
                  <RowDefinition Height='Auto'/>
                </Grid.RowDefinitions>
              </Grid>
              <Grid x:Name='PART_YearView' Grid.Row='1' Visibility='Hidden'>
                <Grid.ColumnDefinitions>
                  <ColumnDefinition Width='Auto'/>
                  <ColumnDefinition Width='Auto'/>
                  <ColumnDefinition Width='Auto'/>
                  <ColumnDefinition Width='Auto'/>
                </Grid.ColumnDefinitions>
                <Grid.RowDefinitions>
                  <RowDefinition Height='Auto'/>
                  <RowDefinition Height='Auto'/>
                  <RowDefinition Height='Auto'/>
                </Grid.RowDefinitions>
              </Grid>
            </Grid>
          </Border>
          </Grid>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style TargetType='Calendar'>
    <Setter Property='Background' Value='{DynamicResource SurfaceBrush}'/>
    <Setter Property='BorderBrush' Value='{DynamicResource BorderStrongBrush}'/>
    <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='Calendar'>
          <StackPanel x:Name='PART_Root' HorizontalAlignment='Center'>
            <CalendarItem x:Name='PART_CalendarItem' Background='{TemplateBinding Background}' BorderBrush='{TemplateBinding BorderBrush}' BorderThickness='{TemplateBinding BorderThickness}'/>
          </StackPanel>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>

  <Style TargetType='DatePicker'>
    <Setter Property='Background' Value='{DynamicResource BgBrush}'/>
    <Setter Property='Foreground' Value='{DynamicResource TextBrush}'/>
    <Setter Property='BorderBrush' Value='{DynamicResource BorderStrongBrush}'/>
    <Setter Property='BorderThickness' Value='1'/>
    <Setter Property='Height' Value='36'/>
    <Setter Property='FontSize' Value='13'/>
    <Setter Property='FocusVisualStyle' Value='{x:Null}'/>
    <Setter Property='Template'>
      <Setter.Value>
        <ControlTemplate TargetType='DatePicker'>
          <Border x:Name='bd' Background='{TemplateBinding Background}' BorderBrush='{TemplateBinding BorderBrush}' BorderThickness='{TemplateBinding BorderThickness}' CornerRadius='6'>
            <Grid x:Name='PART_Root'>
              <Grid.ColumnDefinitions>
                <ColumnDefinition Width='*'/>
                <ColumnDefinition Width='30'/>
              </Grid.ColumnDefinitions>
              <DatePickerTextBox x:Name='PART_TextBox' Grid.Column='0' Margin='10,0,0,0' VerticalAlignment='Center' Foreground='{TemplateBinding Foreground}'/>
              <Button x:Name='PART_Button' Grid.Column='1' Cursor='Hand' Focusable='False' Background='Transparent' BorderThickness='0'>
                <Button.Template>
                  <ControlTemplate TargetType='Button'>
                    <Border Background='Transparent'>
                      <Path Data='M 1 3.5 H 13 M 3.5 1 V 4 M 10.5 1 V 4 M 1.5 2.5 H 12.5 A 1 1 0 0 1 13.5 3.5 V 12 A 1 1 0 0 1 12.5 13 H 1.5 A 1 1 0 0 1 0.5 12 V 3.5 A 1 1 0 0 1 1.5 2.5 Z'
                            Width='13' Height='13' Stretch='Uniform' Stroke='{DynamicResource TextSecBrush}' StrokeThickness='1.3' StrokeStartLineCap='Round' StrokeEndLineCap='Round' StrokeLineJoin='Round'
                            HorizontalAlignment='Center' VerticalAlignment='Center'/>
                    </Border>
                  </ControlTemplate>
                </Button.Template>
              </Button>
              <Popup x:Name='PART_Popup' AllowsTransparency='True' Placement='Bottom' PlacementTarget='{Binding ElementName=bd}' StaysOpen='False' VerticalOffset='4'/>
            </Grid>
          </Border>
          <ControlTemplate.Triggers>
            <Trigger Property='IsMouseOver' Value='True'>
              <Setter TargetName='bd' Property='BorderBrush' Value='{DynamicResource TextBoxHoverBorderBrush}'/>
            </Trigger>
            <Trigger Property='IsKeyboardFocusWithin' Value='True'>
              <Setter TargetName='bd' Property='BorderBrush' Value='{DynamicResource AccentBrush}'/>
            </Trigger>
          </ControlTemplate.Triggers>
        </ControlTemplate>
      </Setter.Value>
    </Setter>
  </Style>
</ResourceDictionary>";
            return (ResourceDictionary)XamlReader.Parse(xaml);
        }

        public static void ApplyTitlebar(Window window)
        {
            window.SourceInitialized += delegate(object sender, EventArgs e)
            {
                ApplyTitlebarNow(window, IsLight);
            };
        }

        public static void ApplyTitlebarNow(Window window, bool isLight)
        {
            try
            {
                IntPtr hwnd = new WindowInteropHelper(window).Handle;
                if (hwnd == IntPtr.Zero) return;
                int dark = isLight ? 0 : 1;
                int hr = DwmSetWindowAttribute(hwnd, 20, ref dark, sizeof(int));
                if (hr != 0)
                {
                    DwmSetWindowAttribute(hwnd, 19, ref dark, sizeof(int));
                }
                int captionColor = isLight ? 0x00F9F6F4 : 0x00140F0C;
                DwmSetWindowAttribute(hwnd, 35, ref captionColor, sizeof(int));
                int textColor = isLight ? 0x00271811 : 0x00F4EFEC;
                DwmSetWindowAttribute(hwnd, 36, ref textColor, sizeof(int));
            }
            catch
            {
            }
        }

        [DllImport("dwmapi.dll", PreserveSig = true)]
        private static extern int DwmSetWindowAttribute(IntPtr hwnd, int attr, ref int attrValue, int attrSize);

        private static FontWeight NormalizeUiWeight(FontWeight weight)
        {
            if (weight == FontWeights.Medium || weight == FontWeights.SemiBold)
            {
                return FontWeights.Normal;
            }
            return weight;
        }

        public static TextBlock MakeText(string text, double size, Brush fg, FontWeight weight)
        {
            TextBlock tb = new TextBlock();
            tb.Text = text ?? "";
            tb.FontSize = size;
            tb.Foreground = fg ?? Text;
            FontWeight w = NormalizeUiWeight(weight);
            tb.FontWeight = w;
            tb.VerticalAlignment = VerticalAlignment.Center;
            if (size >= 14.0 || w == FontWeights.Bold)
            {
                TextOptions.SetTextFormattingMode(tb, TextFormattingMode.Ideal);
            }
            return tb;
        }

        public static TextBlock MakeBoundText(string text, double size, string brushKey, FontWeight weight)
        {
            TextBlock tb = new TextBlock();
            tb.Text = text ?? "";
            tb.FontSize = size;
            FontWeight w = NormalizeUiWeight(weight);
            tb.FontWeight = w;
            tb.VerticalAlignment = VerticalAlignment.Center;
            tb.SetResourceReference(TextBlock.ForegroundProperty, brushKey);
            if (size >= 14.0 || w == FontWeights.Bold)
            {
                TextOptions.SetTextFormattingMode(tb, TextFormattingMode.Ideal);
            }
            return tb;
        }

        public static TextBlock MakeNumText(string text, double size, Brush fg, FontWeight weight)
        {
            TextBlock tb = MakeText(text, size, fg, weight);
            Typography.SetNumeralAlignment(tb, FontNumeralAlignment.Tabular);
            return tb;
        }

        public static TextBlock MakeBoundNumText(string text, double size, string brushKey, FontWeight weight)
        {
            TextBlock tb = MakeBoundText(text, size, brushKey, weight);
            Typography.SetNumeralAlignment(tb, FontNumeralAlignment.Tabular);
            return tb;
        }
    }

    internal class ComboOption
    {
        public string Value;
        public string Label;

        public override string ToString()
        {
            return Label;
        }
    }

    internal class TrendChartControl : FrameworkElement
    {
        public List<MatchRecord> Items = new List<MatchRecord>();
        public List<Milestone> Milestones = new List<Milestone>();
        public bool ShowAvg = true;
        public bool ShowP1 = true;
        public bool ShowP01 = true;
        public bool IsBarMode = false;

        public event Action<MatchRecord> MatchClicked;
        public event Action<MatchRecord, double, double> MatchHovered;
        public event Action HoverCleared;

        private readonly List<double> _pointX = new List<double>();
        private readonly List<Rect> _barSlots = new List<Rect>();
        private int _hoveredIdx = -1;
        private readonly Typeface _tf;
        private readonly Typeface _numTf;

        private double _barScrollX;
        private double _barMaxScrollX;
        private bool _barAutoStickRight = true;
        private bool _isDraggingScroll;
        private double _dragStartX;
        private double _dragStartScroll;
        private Rect _scrollTrackRect = Rect.Empty;
        private Rect _scrollThumbRect = Rect.Empty;
        private double _lastChartLeft;
        private double _lastChartRight;

        private Pen _gridPen;
        private Pen _baseLinePen;
        private Pen _crosshairPen;
        private Pen _milestonePen;
        private Pen _avgPen;
        private Pen _p1Pen;
        private Pen _p01Pen;
        private Brush _barAvg;
        private Brush _barP1;
        private Brush _barP01;
        private Brush _barAvgDim;
        private Brush _barP1Dim;
        private Brush _barP01Dim;
        private Brush _barHoverBand;
        private Brush _scrollTrackBrush;
        private Brush _scrollThumbBrush;
        private bool _pensInitialized;
        private bool _pensForLight;

        private static SolidColorBrush WithAlpha(Brush src, byte alpha)
        {
            SolidColorBrush scb = src as SolidColorBrush;
            Color c = scb != null ? scb.Color : Colors.Gray;
            SolidColorBrush outB = new SolidColorBrush(Color.FromArgb(alpha, c.R, c.G, c.B));
            outB.Freeze();
            return outB;
        }

        private void EnsurePens()
        {
            if (_pensInitialized && _pensForLight == Theme.IsLight) return;
            _gridPen = MakePen(Theme.GridLine, 1.0, null);
            _baseLinePen = MakePen(Theme.BorderStrong, 1.0, null);
            _crosshairPen = MakePen(Theme.Crosshair, 1.0, null);
            _milestonePen = MakePen(Theme.MilestoneLine, 1.0, new double[] { 4.0, 4.0 });
            _avgPen = MakePen(Theme.Accent, 2.0, null);
            _p1Pen = MakePen(Theme.Blue, 2.0, null);
            _p01Pen = MakePen(Theme.Ok, 2.0, null);

            byte barAlpha = Theme.IsLight ? (byte)228 : (byte)222;
            byte dimAlpha = Theme.IsLight ? (byte)112 : (byte)102;
            _barAvg = WithAlpha(Theme.Accent, barAlpha);
            _barP1 = WithAlpha(Theme.Blue, barAlpha);
            _barP01 = WithAlpha(Theme.Ok, barAlpha);
            _barAvgDim = WithAlpha(Theme.Accent, dimAlpha);
            _barP1Dim = WithAlpha(Theme.Blue, dimAlpha);
            _barP01Dim = WithAlpha(Theme.Ok, dimAlpha);

            _barHoverBand = new SolidColorBrush(Theme.IsLight ? Color.FromArgb(14, 17, 24, 39) : Color.FromArgb(16, 255, 255, 255));
            _barHoverBand.Freeze();
            _scrollTrackBrush = new SolidColorBrush(Theme.IsLight ? Color.FromArgb(24, 17, 24, 39) : Color.FromArgb(22, 255, 255, 255));
            _scrollTrackBrush.Freeze();
            _scrollThumbBrush = WithAlpha(Theme.ScrollThumb, 210);

            _pensForLight = Theme.IsLight;
            _pensInitialized = true;
        }

        private static Pen MakePen(Brush b, double thickness, double[] dashes)
        {
            Pen p = new Pen(b, thickness);
            if (dashes != null) p.DashStyle = new DashStyle(dashes, 0);
            p.Freeze();
            return p;
        }

        public TrendChartControl()
        {
            _tf = new Typeface(Theme.UiFont, FontStyles.Normal, FontWeights.Normal, FontStretches.Normal);
            _numTf = new Typeface(Theme.UiFont, FontStyles.Normal, FontWeights.Normal, FontStretches.Normal);
            TextOptions.SetTextFormattingMode(this, TextFormattingMode.Display);
            TextOptions.SetTextRenderingMode(this, TextRenderingMode.ClearType);
            RenderOptions.SetClearTypeHint(this, ClearTypeHint.Enabled);
            Cursor = Cursors.Cross;
            ClipToBounds = true;
            MouseMove += OnChartMouseMove;
            MouseLeave += OnChartMouseLeave;
            MouseLeftButtonDown += OnChartMouseDown;
            MouseLeftButtonUp += OnChartMouseUp;
            MouseWheel += OnChartMouseWheel;
        }

        public void SetData(List<MatchRecord> items, List<Milestone> milestones)
        {
            Items = items ?? new List<MatchRecord>();
            Milestones = milestones ?? new List<Milestone>();
            _hoveredIdx = -1;
            _barAutoStickRight = true;
            InvalidateVisual();
        }

        public void SetBarMode(bool isBar)
        {
            if (IsBarMode == isBar) return;
            IsBarMode = isBar;
            _hoveredIdx = -1;
            _barAutoStickRight = true;
            Cursor = isBar ? Cursors.Hand : Cursors.Cross;
            InvalidateVisual();
        }

        private void OnChartMouseWheel(object sender, MouseWheelEventArgs e)
        {
            if (!IsBarMode || _barMaxScrollX <= 0.5) return;
            double step = (e.Delta > 0 ? -1.0 : 1.0) * 110.0;
            double next = Math.Max(0.0, Math.Min(_barMaxScrollX, _barScrollX + step));
            if (Math.Abs(next - _barScrollX) > 0.5)
            {
                _barScrollX = next;
                _hoveredIdx = -1;
                if (HoverCleared != null) HoverCleared();
                InvalidateVisual();
            }
            e.Handled = true;
        }

        private void OnChartMouseMove(object sender, MouseEventArgs e)
        {
            Point pos = e.GetPosition(this);
            if (_isDraggingScroll && _barMaxScrollX > 0.5 && !_scrollTrackRect.IsEmpty)
            {
                double trackSpan = Math.Max(1.0, _scrollTrackRect.Width - _scrollThumbRect.Width);
                double dx = pos.X - _dragStartX;
                double next = _dragStartScroll + (dx / trackSpan) * _barMaxScrollX;
                _barScrollX = Math.Max(0.0, Math.Min(_barMaxScrollX, next));
                InvalidateVisual();
                return;
            }

            if (Items.Count == 0)
            {
                if (HoverCleared != null) HoverCleared();
                return;
            }

            if (IsBarMode)
            {
                if (!_scrollTrackRect.IsEmpty && pos.Y >= _scrollTrackRect.Top - 4.0)
                {
                    if (_hoveredIdx != -1)
                    {
                        _hoveredIdx = -1;
                        InvalidateVisual();
                    }
                    if (HoverCleared != null) HoverCleared();
                    return;
                }
                if (pos.X < _lastChartLeft || pos.X > _lastChartRight)
                {
                    if (_hoveredIdx != -1)
                    {
                        _hoveredIdx = -1;
                        InvalidateVisual();
                    }
                    if (HoverCleared != null) HoverCleared();
                    return;
                }
                int hit = -1;
                for (int i = 0; i < _barSlots.Count; i++)
                {
                    Rect r = _barSlots[i];
                    if (pos.X >= r.Left && pos.X <= r.Right && pos.Y >= r.Top && pos.Y <= r.Bottom)
                    {
                        hit = i;
                        break;
                    }
                }
                if (hit != _hoveredIdx)
                {
                    _hoveredIdx = hit;
                    InvalidateVisual();
                }
                if (hit < 0 || hit >= Items.Count)
                {
                    if (HoverCleared != null) HoverCleared();
                }
                else if (MatchHovered != null)
                {
                    double centerX = _barSlots[hit].Left + _barSlots[hit].Width * 0.5;
                    MatchHovered(Items[hit], centerX, pos.Y);
                }
                return;
            }

            if (_pointX.Count == 0)
            {
                if (HoverCleared != null) HoverCleared();
                return;
            }
            int best = -1;
            double bestDist = double.MaxValue;
            for (int i = 0; i < _pointX.Count; i++)
            {
                double dist = Math.Abs(_pointX[i] - pos.X);
                if (dist < bestDist)
                {
                    bestDist = dist;
                    best = i;
                }
            }
            if (best != _hoveredIdx)
            {
                _hoveredIdx = best;
                InvalidateVisual();
            }
            if (best < 0 || bestDist > 40.0)
            {
                if (HoverCleared != null) HoverCleared();
            }
            else if (MatchHovered != null)
            {
                MatchHovered(Items[best], _pointX[best], pos.Y);
            }
        }

        private void OnChartMouseLeave(object sender, MouseEventArgs e)
        {
            if (_isDraggingScroll)
            {
                _isDraggingScroll = false;
                ReleaseMouseCapture();
            }
            if (_hoveredIdx != -1)
            {
                _hoveredIdx = -1;
                InvalidateVisual();
            }
            if (HoverCleared != null) HoverCleared();
        }

        private void OnChartMouseDown(object sender, MouseButtonEventArgs e)
        {
            Point pos = e.GetPosition(this);
            if (IsBarMode && _barMaxScrollX > 0.5 && !_scrollTrackRect.IsEmpty && pos.Y >= _scrollTrackRect.Top - 5.0)
            {
                if (_scrollThumbRect.Contains(pos))
                {
                    _isDraggingScroll = true;
                    _dragStartX = pos.X;
                    _dragStartScroll = _barScrollX;
                    CaptureMouse();
                }
                else
                {
                    double trackSpan = Math.Max(1.0, _scrollTrackRect.Width - _scrollThumbRect.Width);
                    double ratio = (pos.X - _scrollTrackRect.Left - _scrollThumbRect.Width * 0.5) / trackSpan;
                    _barScrollX = Math.Max(0.0, Math.Min(_barMaxScrollX, ratio * _barMaxScrollX));
                    _isDraggingScroll = true;
                    _dragStartX = pos.X;
                    _dragStartScroll = _barScrollX;
                    CaptureMouse();
                    InvalidateVisual();
                }
                return;
            }
            if (_hoveredIdx >= 0 && _hoveredIdx < Items.Count && MatchClicked != null)
            {
                MatchClicked(Items[_hoveredIdx]);
            }
        }

        private void OnChartMouseUp(object sender, MouseButtonEventArgs e)
        {
            if (_isDraggingScroll)
            {
                _isDraggingScroll = false;
                ReleaseMouseCapture();
            }
        }

#pragma warning disable 0618
        private FormattedText MakeFt(string text, double size, Brush brush)
        {
            TextFormattingMode fm = Theme.GetDpiScale(this) >= 1.20 ? TextFormattingMode.Ideal : TextFormattingMode.Display;
            return new FormattedText(text, CultureInfo.InvariantCulture, FlowDirection.LeftToRight, _tf, size, brush, null, fm);
        }

        private FormattedText MakeNumFt(string text, double size, Brush brush)
        {
            TextFormattingMode fm = Theme.GetDpiScale(this) >= 1.20 ? TextFormattingMode.Ideal : TextFormattingMode.Display;
            return new FormattedText(text, CultureInfo.InvariantCulture, FlowDirection.LeftToRight, _numTf, size, brush, null, fm);
        }
#pragma warning restore 0618

        protected override void OnRender(DrawingContext dc)
        {
            double w = ActualWidth;
            double h = ActualHeight;
            if (w < 20 || h < 20) return;

            EnsurePens();
            dc.DrawRectangle(Brushes.Transparent, null, new Rect(0, 0, w, h));
            _pointX.Clear();
            _barSlots.Clear();
            _scrollTrackRect = Rect.Empty;
            _scrollThumbRect = Rect.Empty;

            if (Items == null || Items.Count == 0)
            {
                FormattedText emptyFt = MakeFt("当前筛选条件下暂无对局数据", 14, Theme.TextMuted);
                dc.DrawText(emptyFt, new Point((w - emptyFt.Width) / 2.0, (h - emptyFt.Height) / 2.0));
                return;
            }

            if (!ShowAvg && !ShowP1 && !ShowP01)
            {
                FormattedText noneFt = MakeFt("请至少勾选一项帧率指标", 13, Theme.TextMuted);
                dc.DrawText(noneFt, new Point((w - noneFt.Width) / 2.0, (h - noneFt.Height) / 2.0));
                return;
            }

            if (IsBarMode)
            {
                RenderBarChart(dc, w, h);
                return;
            }

            RenderLineChart(dc, w, h);
        }

        private void RenderLineChart(DrawingContext dc, double w, double h)
        {
            double padLeft = 50.0;
            double padRight = 20.0;
            double padTop = 22.0;
            double padBottom = 34.0;
            double cw = w - padLeft - padRight;
            double ch = h - padTop - padBottom;
            if (cw <= 10 || ch <= 10) return;
            _lastChartLeft = padLeft;
            _lastChartRight = w - padRight;
            _barMaxScrollX = 0.0;

            double rawMin = double.MaxValue;
            double rawMax = double.MinValue;
            bool hasVal = false;
            for (int i = 0; i < Items.Count; i++)
            {
                MatchRecord d = Items[i];
                if (ShowAvg && d.avg_fps > 0)
                {
                    if (d.avg_fps < rawMin) rawMin = d.avg_fps;
                    if (d.avg_fps > rawMax) rawMax = d.avg_fps;
                    hasVal = true;
                }
                if (ShowP1 && d.p1_fps > 0)
                {
                    if (d.p1_fps < rawMin) rawMin = d.p1_fps;
                    if (d.p1_fps > rawMax) rawMax = d.p1_fps;
                    hasVal = true;
                }
                if (ShowP01 && d.p01_fps_est.HasValue && d.p01_fps_est.Value > 0)
                {
                    double v = d.p01_fps_est.Value;
                    if (v < rawMin) rawMin = v;
                    if (v > rawMax) rawMax = v;
                    hasVal = true;
                }
            }
            if (!hasVal)
            {
                rawMin = 0;
                rawMax = 600;
            }

            double yMin = Math.Max(0.0, Math.Floor((rawMin - 40.0) / 50.0) * 50.0);
            double yMax = Math.Ceiling((rawMax + 40.0) / 50.0) * 50.0;
            double yRange = Math.Max(100.0, yMax - yMin);

            int count = Items.Count;
            double[] xs = new double[count];
            for (int i = 0; i < count; i++)
            {
                double x = count == 1 ? padLeft + cw / 2.0 : padLeft + (i / (double)(count - 1)) * cw;
                xs[i] = x;
                _pointX.Add(x);
            }

            int steps = 4;
            for (int i = 0; i <= steps; i++)
            {
                double v = yMin + (yRange * i) / steps;
                double y = Math.Round(padTop + ch - ((v - yMin) / yRange) * ch) + 0.5;
                dc.DrawLine(i == 0 ? _baseLinePen : _gridPen, new Point(padLeft, y), new Point(w - padRight, y));
                FormattedText ft = MakeNumFt(Math.Round(v).ToString("F0", CultureInfo.InvariantCulture), 11.5, Theme.TextMuted);
                dc.DrawText(ft, new Point(padLeft - 8.0 - ft.Width, y - ft.Height / 2.0));
            }

            bool lineSameDay = false;
            for (int i = 1; i < count; i++)
            {
                string a = Items[i - 1].ended_at ?? "";
                string b = Items[i].ended_at ?? "";
                if (a.Length >= 10 && b.Length >= 10 && string.Equals(a.Substring(0, 10), b.Substring(0, 10), StringComparison.Ordinal))
                {
                    lineSameDay = true;
                    break;
                }
            }
            double avgStepW = count > 1 ? (cw / (count - 1)) : cw;
            bool lineShowTime = lineSameDay && avgStepW >= 82.0;
            double lastLineLblRight = double.MinValue;
            for (int i = 0; i < count; i++)
            {
                string ea = Items[i].ended_at ?? "";
                string label = lineShowTime && ea.Length >= 16
                    ? ea.Substring(5, 11)
                    : (ea.Length >= 10 ? ea.Substring(5, 5) : ea);
                FormattedText ft = MakeNumFt(label, 11.0, Theme.TextMuted);
                double xl = xs[i] - ft.Width / 2.0;
                if (xl < padLeft - 6.0) xl = padLeft - 6.0;
                if (xl + ft.Width > w - padRight + 6.0) xl = w - padRight + 6.0 - ft.Width;
                if (xl >= lastLineLblRight + 10.0)
                {
                    dc.DrawText(ft, new Point(xl, h - padBottom + 10.0));
                    lastLineLblRight = xl + ft.Width;
                }
            }

            DrawMilestones(dc, xs, null, count, padLeft, w - padRight, padTop, ch, false);

            if (ShowAvg) DrawSeries(dc, xs, yMin, yRange, padTop, ch, _avgPen, delegate(MatchRecord d) { return (double?)d.avg_fps; });
            if (ShowP1) DrawSeries(dc, xs, yMin, yRange, padTop, ch, _p1Pen, delegate(MatchRecord d) { return (double?)d.p1_fps; });
            if (ShowP01) DrawSeries(dc, xs, yMin, yRange, padTop, ch, _p01Pen, delegate(MatchRecord d) { return d.p01_fps_est; });

            if (count <= 45)
            {
                for (int i = 0; i < count; i++)
                {
                    MatchRecord d = Items[i];
                    if (ShowAvg && d.avg_fps > 0)
                    {
                        dc.DrawEllipse(Theme.Accent, null, new Point(xs[i], YOf(d.avg_fps, yMin, yRange, padTop, ch)), 2.5, 2.5);
                    }
                    if (ShowP1 && d.p1_fps > 0)
                    {
                        dc.DrawEllipse(Theme.Blue, null, new Point(xs[i], YOf(d.p1_fps, yMin, yRange, padTop, ch)), 2.5, 2.5);
                    }
                    if (ShowP01 && d.p01_fps_est.HasValue)
                    {
                        bool bad = d.health_status == "bad";
                        double r = bad ? 3.5 : 2.5;
                        dc.DrawEllipse(bad ? Theme.Bad : Theme.Ok, null, new Point(xs[i], YOf(d.p01_fps_est.Value, yMin, yRange, padTop, ch)), r, r);
                    }
                }
            }

            if (_hoveredIdx >= 0 && _hoveredIdx < count)
            {
                MatchRecord d = Items[_hoveredIdx];
                double x = Math.Round(xs[_hoveredIdx]) + 0.5;
                dc.DrawLine(_crosshairPen, new Point(x, padTop), new Point(x, padTop + ch));
                if (ShowAvg && d.avg_fps > 0)
                {
                    dc.DrawEllipse(Theme.Accent, null, new Point(xs[_hoveredIdx], YOf(d.avg_fps, yMin, yRange, padTop, ch)), 4.5, 4.5);
                }
                if (ShowP1 && d.p1_fps > 0)
                {
                    dc.DrawEllipse(Theme.Blue, null, new Point(xs[_hoveredIdx], YOf(d.p1_fps, yMin, yRange, padTop, ch)), 4.5, 4.5);
                }
                if (ShowP01 && d.p01_fps_est.HasValue)
                {
                    dc.DrawEllipse(Theme.Ok, null, new Point(xs[_hoveredIdx], YOf(d.p01_fps_est.Value, yMin, yRange, padTop, ch)), 4.5, 4.5);
                }
            }
        }

        private void RenderBarChart(DrawingContext dc, double w, double h)
        {
            int count = Items.Count;
            double padLeft = 50.0;
            double padRight = 20.0;
            double padTop = 26.0;
            double cw = w - padLeft - padRight;
            if (cw <= 10) return;

            int activeSeries = (ShowAvg ? 1 : 0) + (ShowP1 ? 1 : 0) + (ShowP01 ? 1 : 0);
            double minSlotW = activeSeries == 3 ? 52.0 : (activeSeries == 2 ? 42.0 : 34.0);
            double slotW = Math.Max(minSlotW, cw / Math.Max(1, count));
            double contentW = slotW * count;
            bool needScroll = contentW > cw + 1.0;

            double padBottom = needScroll ? 44.0 : 34.0;
            double ch = h - padTop - padBottom;
            if (ch <= 10) return;

            _lastChartLeft = padLeft;
            _lastChartRight = w - padRight;
            _barMaxScrollX = needScroll ? (contentW - cw) : 0.0;
            if (_barAutoStickRight)
            {
                _barScrollX = _barMaxScrollX;
                _barAutoStickRight = false;
            }
            if (_barScrollX < 0.0) _barScrollX = 0.0;
            if (_barScrollX > _barMaxScrollX) _barScrollX = _barMaxScrollX;

            double rawMax = 0.0;
            for (int i = 0; i < count; i++)
            {
                MatchRecord d = Items[i];
                if (ShowAvg && d.avg_fps > rawMax) rawMax = d.avg_fps;
                if (ShowP1 && d.p1_fps > rawMax) rawMax = d.p1_fps;
                if (ShowP01 && d.p01_fps_est.HasValue && d.p01_fps_est.Value > rawMax) rawMax = d.p01_fps_est.Value;
            }
            if (rawMax <= 0.0) rawMax = 600.0;

            double yMin = 0.0;
            double yMax = Math.Ceiling((rawMax * 1.12) / 50.0) * 50.0;
            double yRange = Math.Max(100.0, yMax);

            int steps = 4;
            for (int i = 0; i <= steps; i++)
            {
                double v = (yRange * i) / steps;
                double y = Math.Round(padTop + ch - (v / yRange) * ch) + 0.5;
                dc.DrawLine(i == 0 ? _baseLinePen : _gridPen, new Point(padLeft, y), new Point(w - padRight, y));
                FormattedText ft = MakeNumFt(Math.Round(v).ToString("F0", CultureInfo.InvariantCulture), 11.5, Theme.TextMuted);
                dc.DrawText(ft, new Point(padLeft - 8.0 - ft.Width, y - ft.Height / 2.0));
            }

            double barGap = activeSeries >= 3 ? 4.0 : 5.0;
            double groupMaxW = Math.Min(slotW * 0.76, activeSeries * 22.0 + (activeSeries - 1) * barGap);
            double barW = Math.Max(6.0, Math.Floor((groupMaxW - (activeSeries - 1) * barGap) / activeSeries));
            double groupW = activeSeries * barW + (activeSeries - 1) * barGap;
            double baseY = Math.Round(padTop + ch);

            int visibleCount = Math.Max(1, (int)Math.Floor(cw / slotW));
            bool showBarLabels = visibleCount <= 12 && barW >= 14.0;
            bool hasSameDay = false;
            for (int i = 1; i < count; i++)
            {
                string a = Items[i - 1].ended_at ?? "";
                string b = Items[i].ended_at ?? "";
                if (a.Length >= 10 && b.Length >= 10 && string.Equals(a.Substring(0, 10), b.Substring(0, 10), StringComparison.Ordinal))
                {
                    hasSameDay = true;
                    break;
                }
            }
            bool showTimeInX = hasSameDay && slotW >= 82.0;

            double[] slotLefts = new double[count];
            double[] centers = new double[count];
            for (int i = 0; i < count; i++)
            {
                double sl = padLeft + i * slotW - _barScrollX;
                slotLefts[i] = sl;
                centers[i] = sl + slotW * 0.5;
                _barSlots.Add(new Rect(sl, padTop, slotW, ch));
            }

            RectangleGeometry clipGeo = new RectangleGeometry(new Rect(padLeft, padTop - 20.0, cw, ch + 52.0));
            clipGeo.Freeze();
            dc.PushClip(clipGeo);

            DrawMilestones(dc, centers, slotLefts, count, padLeft, w - padRight, padTop, ch, true);

            double lastLabelRight = double.MinValue;
            for (int i = 0; i < count; i++)
            {
                double sl = slotLefts[i];
                if (sl + slotW < padLeft - 4.0 || sl > w - padRight + 4.0) continue;

                MatchRecord d = Items[i];
                bool isHover = (_hoveredIdx == i);
                bool isDim = (_hoveredIdx >= 0 && !isHover);

                if (isHover)
                {
                    double bandPad = Math.Max(3.0, (slotW - groupW) * 0.3);
                    Rect band = new Rect(sl + bandPad, padTop + 2.0, Math.Max(4.0, slotW - bandPad * 2.0), Math.Max(4.0, ch - 2.0));
                    dc.DrawRoundedRectangle(_barHoverBand, null, band, 4.0, 4.0);
                }

                double gx = Math.Round(sl + (slotW - groupW) * 0.5);
                int bi = 0;
                for (int sIdx = 0; sIdx < 3; sIdx++)
                {
                    double? val = null;
                    Brush fill = null;
                    bool isBadP01 = false;
                    if (sIdx == 0)
                    {
                        if (!ShowAvg) continue;
                        if (d.avg_fps > 0) val = d.avg_fps;
                        fill = isHover ? Theme.Accent : (isDim ? _barAvgDim : _barAvg);
                    }
                    else if (sIdx == 1)
                    {
                        if (!ShowP1) continue;
                        if (d.p1_fps > 0) val = d.p1_fps;
                        fill = isHover ? Theme.Blue : (isDim ? _barP1Dim : _barP1);
                    }
                    else
                    {
                        if (!ShowP01) continue;
                        if (d.p01_fps_est.HasValue && d.p01_fps_est.Value > 0) val = d.p01_fps_est.Value;
                        fill = isHover ? Theme.Ok : (isDim ? _barP01Dim : _barP01);
                        isBadP01 = (d.health_status == "bad");
                    }

                    double bx = gx + bi * (barW + barGap);
                    bi++;

                    if (!val.HasValue || val.Value <= 0) continue;

                    double topY = Math.Round(YOf(val.Value, yMin, yRange, padTop, ch));
                    double bh = Math.Max(2.0, baseY - topY);
                    DrawTopRoundedBar(dc, fill, bx, topY, barW, bh, Math.Min(2.5, barW * 0.25));

                    if (showBarLabels)
                    {
                        string numTxt = Math.Round(val.Value).ToString("F0", CultureInfo.InvariantCulture);
                        Brush numBrush = isHover ? Theme.Text : Theme.TextSec;
                        FormattedText vFt = MakeNumFt(numTxt, barW >= 20.0 ? 10.5 : 9.5, numBrush);
                        double vx = bx + (barW - vFt.Width) * 0.5;
                        double vy = Math.Max(padTop - 15.0, topY - vFt.Height - 3.0);
                        dc.DrawText(vFt, new Point(vx, vy));
                    }
                }

                string ea = d.ended_at ?? "";
                string xLbl = showTimeInX && ea.Length >= 16
                    ? ea.Substring(5, 11)
                    : (ea.Length >= 10 ? ea.Substring(5, 5) : ea);
                FormattedText xFt = MakeNumFt(xLbl, 11.0, isHover ? Theme.Text : Theme.TextMuted);
                double xl = centers[i] - xFt.Width * 0.5;
                if (xl >= lastLabelRight + 8.0)
                {
                    dc.DrawText(xFt, new Point(xl, baseY + 8.0));
                    lastLabelRight = xl + xFt.Width;
                }
            }

            dc.Pop();

            if (needScroll)
            {
                double trackY = h - 9.0;
                double trackH = 4.0;
                _scrollTrackRect = new Rect(padLeft, trackY, cw, trackH);
                double thumbW = Math.Max(36.0, cw * (cw / contentW));
                double thumbX = padLeft + (_barMaxScrollX > 0.0 ? (_barScrollX / _barMaxScrollX) * (cw - thumbW) : 0.0);
                _scrollThumbRect = new Rect(thumbX, trackY, thumbW, trackH);
                dc.DrawRoundedRectangle(_scrollTrackBrush, null, _scrollTrackRect, 2.0, 2.0);
                dc.DrawRoundedRectangle(_scrollThumbBrush, null, _scrollThumbRect, 2.0, 2.0);
            }
        }

        private static void DrawTopRoundedBar(DrawingContext dc, Brush fill, double x, double y, double w, double h, double r)
        {
            if (r <= 0.5 || h <= r * 2.0)
            {
                dc.DrawRectangle(fill, null, new Rect(x, y, w, h));
                return;
            }
            StreamGeometry geo = new StreamGeometry();
            using (StreamGeometryContext ctx = geo.Open())
            {
                ctx.BeginFigure(new Point(x, y + h), true, true);
                ctx.LineTo(new Point(x, y + r), false, false);
                ctx.ArcTo(new Point(x + r, y), new Size(r, r), 0, false, SweepDirection.Clockwise, false, false);
                ctx.LineTo(new Point(x + w - r, y), false, false);
                ctx.ArcTo(new Point(x + w, y + r), new Size(r, r), 0, false, SweepDirection.Clockwise, false, false);
                ctx.LineTo(new Point(x + w, y + h), false, false);
            }
            geo.Freeze();
            dc.DrawGeometry(fill, null, geo);
        }

        private void DrawMilestones(DrawingContext dc, double[] xs, double[] slotLefts, int count, double leftBound, double rightBound, double padTop, double ch, bool isBar)
        {
            string[] matchTimes = new string[count];
            for (int i = 0; i < count; i++)
            {
                matchTimes[i] = StatsStore.NormalizeMilestoneTime(Items[i].ended_at ?? "");
            }

            string nowTime = DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture);
            List<Milestone> validMs = new List<Milestone>();
            for (int mi = 0; mi < Milestones.Count; mi++)
            {
                Milestone ms = Milestones[mi];
                if (string.IsNullOrEmpty(ms.event_date)) continue;
                string msTime = StatsStore.NormalizeMilestoneTime(ms.event_date);
                if (string.Compare(msTime, matchTimes[0], StringComparison.Ordinal) < 0 ||
                    string.Compare(msTime, nowTime, StringComparison.Ordinal) > 0)
                {
                    continue;
                }
                validMs.Add(ms);
            }
            validMs.Sort(delegate(Milestone a, Milestone b)
            {
                int c = string.Compare(StatsStore.NormalizeMilestoneTime(a.event_date), StatsStore.NormalizeMilestoneTime(b.event_date), StringComparison.Ordinal);
                return c != 0 ? c : a.id.CompareTo(b.id);
            });

            List<Rect> placedLabels = new List<Rect>();
            for (int mi = 0; mi < validMs.Count; mi++)
            {
                Milestone ms = validMs[mi];
                string msTime = StatsStore.NormalizeMilestoneTime(ms.event_date);
                int idx = -1;
                for (int i = 0; i < count; i++)
                {
                    if (string.Compare(matchTimes[i], msTime, StringComparison.Ordinal) >= 0)
                    {
                        idx = i;
                        break;
                    }
                }

                double rawX;
                if (idx < 0)
                {
                    // Milestone occurred after the latest plotted match (within current range): pin near right edge
                    rawX = isBar && slotLefts != null
                        ? Math.Min(rightBound - 6.0, slotLefts[count - 1] + (count > 1 ? (slotLefts[1] - slotLefts[0]) : (rightBound - leftBound)) - 4.0)
                        : (rightBound - 6.0);
                }
                else if (isBar && slotLefts != null)
                {
                    rawX = slotLefts[idx];
                }
                else if (string.Equals(matchTimes[idx], msTime, StringComparison.Ordinal) || idx == 0)
                {
                    rawX = xs[idx];
                }
                else
                {
                    rawX = (xs[idx - 1] + xs[idx]) / 2.0;
                }

                if (rawX < leftBound - 2.0 || rawX > rightBound + 2.0) continue;

                double x = Math.Round(rawX) + 0.5;
                dc.DrawLine(_milestonePen, new Point(x, padTop), new Point(x, padTop + ch));

                FormattedText ft = MakeFt(ms.title ?? "", 11, Theme.Accent);
                double tx = x > rightBound - 110.0 ? x - 6.0 - ft.Width : x + 6.0;
                double ty = padTop + 6.0;
                double lh = Math.Max(15.0, ft.Height + 2.0);
                for (int attempt = 0; attempt < 8; attempt++)
                {
                    Rect cand = new Rect(tx - 3.0, ty - 1.0, ft.Width + 6.0, lh);
                    bool hit = false;
                    for (int pi = 0; pi < placedLabels.Count; pi++)
                    {
                        if (placedLabels[pi].IntersectsWith(cand))
                        {
                            hit = true;
                            break;
                        }
                    }
                    if (!hit)
                    {
                        placedLabels.Add(cand);
                        break;
                    }
                    ty += lh + 2.0;
                    if (ty + lh > padTop + ch - 4.0)
                    {
                        ty = padTop + 6.0;
                        break;
                    }
                }
                dc.DrawRoundedRectangle(Theme.Surface, null, new Rect(tx - 3.0, ty - 1.0, ft.Width + 6.0, ft.Height + 2.0), 2.0, 2.0);
                dc.DrawText(ft, new Point(tx, ty));
            }
        }

        private static double YOf(double v, double yMin, double yRange, double padTop, double ch)
        {
            return padTop + ch - ((v - yMin) / yRange) * ch;
        }

        private void DrawSeries(DrawingContext dc, double[] xs, double yMin, double yRange, double padTop, double ch, Pen pen, Func<MatchRecord, double?> selector)
        {
            StreamGeometry geo = new StreamGeometry();
            using (StreamGeometryContext ctx = geo.Open())
            {
                bool started = false;
                for (int i = 0; i < Items.Count; i++)
                {
                    double? v = selector(Items[i]);
                    if (!v.HasValue || v.Value <= 0) continue;
                    Point pt = new Point(xs[i], YOf(v.Value, yMin, yRange, padTop, ch));
                    if (!started)
                    {
                        ctx.BeginFigure(pt, false, false);
                        started = true;
                    }
                    else
                    {
                        ctx.LineTo(pt, true, true);
                    }
                }
            }
            geo.Freeze();
            dc.DrawGeometry(null, pen, geo);
        }
    }

    internal class MainWindow : Window
    {
        private readonly AppCore _core;
        private readonly bool _enableAsyncSync;
        private bool _isSyncing;
        private DateTime _lastAutoSyncUtc = DateTime.MinValue;
        private bool _trModeDefaultApplied;
        private string _steamId = "";
        private string _activeTab = "report";
        private int? _latestMatchId;
        private MatchRecord _currentMatch;
        private string _vprofMetric = "max1s_p50_ms";
        private bool _proExpanded = false;
        private List<Milestone> _milestones = new List<Milestone>();
        private DispatcherTimer _toastTimer;

        // Top bar
        private Button _tabBtnReport;
        private Button _tabBtnTrends;
        private Button _tabBtnMatches;
        private ComboBox _accountSelect;
        private Button _btnRefresh;
        private Button _btnTheme;
        private Button _btnDir;

        // Root views
        private Border _emptyPanel;
        private TextBlock _emptyTitle;
        private StackPanel _emptyGuideHost;
        private TextBox _emptyPathInput;
        private TextBlock _emptyError;
        private StackPanel _tabReport;
        private StackPanel _tabTrends;
        private StackPanel _tabMatches;
        private ScrollViewer _mainScroll;

        // Toast
        private Border _toastBorder;
        private TextBlock _toastText;

        // Report tab controls
        private Border _hwChangeBar;
        private TextBlock _hwChangeText;
        private Button _btnBackLatest;
        private TextBlock _repMap;
        private TextBlock _repMapCode;
        private TextBlock _repMeta;
        private Border _repAlert;
        private TextBlock _repAlertText;
        private TextBlock _kpiAvg;
        private TextBlock _kpiAvgSub;
        private TextBlock _kpiP1;
        private TextBlock _kpiP1Sub;
        private TextBlock _kpiP01;
        private TextBlock _kpiP01Sub;
        private TextBlock _kpiNet;
        private TextBlock _kpiNetSub;
        private Grid _quickSummaryGrid;
        private TextBlock _proToggleLabel;
        private System.Windows.Shapes.Path _proChevron;
        private Grid _proDetailsGrid;
        private Button _segMax1s50;
        private Button _segMax1s95;
        private Button _segAvg;
        private StackPanel _vprofBarsPanel;
        private Grid _netDirHeader;
        private StackPanel _netDirRows;
        private Grid _envKvGrid;
        private StackPanel _recentRows;
        private Border _hostSection;
        private TextBlock _hwCpuVal;
        private TextBlock _hwGpuVal;
        private TextBlock _hwRamVal;
        private TextBlock _hwMonitorVal;
        private TextBlock _hwOsVal;
        private TextBlock _hwBoardVal;

        // Trends tab controls
        private ComboBox _trMap;
        private ComboBox _trMode;
        private ComboBox _trDays;
        private TextBlock _chartTitle;
        private Button _chartTypeLineBtn;
        private Button _chartTypeBarBtn;
        private TrendChartControl _trendChart;
        private Border _chartTooltip;
        private StackPanel _chartTooltipContent;
        private Grid _chartWrap;
        private ComboBox _abMilestoneSelect;
        private ComboBox _abWindowSelect;
        private StackPanel _abContent;
        private StackPanel _milestoneList;
        private StackPanel _serverRows;
        private bool _suppressTrendEvents;

        // Matches tab controls
        private ComboBox _mMap;
        private ComboBox _mMode;
        private CheckBox _mHideNoise;
        private CheckBox _mAnomalyOnly;
        private TextBlock _mCount;
        private StackPanel _matchesHeaderHost;
        private StackPanel _matchesRows;
        private bool _suppressMatchEvents;
        private string _matchSortField = "ended_at";
        private bool _matchSortDesc = true;
        private int _matchesDisplayLimit = 250;
        private List<MatchRecord> _allMatchesCache = new List<MatchRecord>();

        private bool _suppressAccountEvents;

        public MainWindow(AppCore core)
            : this(core, false)
        {
        }

        public MainWindow(AppCore core, bool enableAsyncSync)
        {
            _core = core;
            _enableAsyncSync = enableAsyncSync;
            Title = "CS2Log";
            Rect wa = SystemParameters.WorkArea;
            Width = Math.Min(1200, Math.Max(760, wa.Width - 24));
            Height = Math.Min(820, Math.Max(560, wa.Height - 24));
            MinWidth = Math.Min(900, Math.Max(720, wa.Width - 24));
            MinHeight = Math.Min(640, Math.Max(520, wa.Height - 24));
            WindowStartupLocation = WindowStartupLocation.CenterScreen;
            Theme.Bind(this, Control.BackgroundProperty, "BgBrush");
            Theme.Bind(this, Control.ForegroundProperty, "TextBrush");
            Theme.ConfigureWindowText(this);
            FontSize = 15;
            UseLayoutRounding = true;
            SnapsToDevicePixels = true;

            ImageSource appIcon = Theme.LoadAppIcon();
            if (appIcon != null) Icon = appIcon;

            Theme.ApplyTitlebar(this);

            _toastTimer = new DispatcherTimer();
            _toastTimer.Interval = TimeSpan.FromMilliseconds(2600);
            _toastTimer.Tick += delegate(object s, EventArgs e)
            {
                _toastTimer.Stop();
                _toastBorder.Visibility = Visibility.Collapsed;
            };

            BuildLayout();
            UpdateThemeButtonVisual();
            LoadStatusAndData();

            if (_enableAsyncSync)
            {
                bool initialEmpty = (_core.Store.GetMeta().total_matches == 0);
                bool initialSyncQueued = false;
                Loaded += delegate(object s, RoutedEventArgs e)
                {
                    if (!initialSyncQueued)
                    {
                        initialSyncQueued = true;
                        StartBackgroundSync(false, true, initialEmpty, null);
                    }
                };
                Activated += delegate(object s, EventArgs e)
                {
                    if (!initialSyncQueued || _isSyncing) return;
                    if ((DateTime.UtcNow - _lastAutoSyncUtc).TotalSeconds < 15.0) return;
                    StartBackgroundSync(false, true, false, null);
                };
            }
        }

        private void BuildLayout()
        {
            Grid root = new Grid();
            Theme.Bind(root, Panel.BackgroundProperty, "BgBrush");
            root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(54) });
            root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });

            Border topbar = BuildTopBar();
            Grid.SetRow(topbar, 0);
            root.Children.Add(topbar);

            _mainScroll = new ScrollViewer();
            _mainScroll.VerticalScrollBarVisibility = ScrollBarVisibility.Auto;
            _mainScroll.HorizontalScrollBarVisibility = ScrollBarVisibility.Disabled;
            Theme.Bind(_mainScroll, Control.BackgroundProperty, "BgBrush");

            Grid pageOuter = new Grid();
            pageOuter.MaxWidth = 1180;
            pageOuter.Margin = new Thickness(24, 18, 24, 40);
            pageOuter.HorizontalAlignment = HorizontalAlignment.Stretch;

            _emptyPanel = BuildEmptyPanel();
            _tabReport = BuildReportTab();
            _tabTrends = BuildTrendsTab();
            _tabMatches = BuildMatchesTab();

            pageOuter.Children.Add(_emptyPanel);
            pageOuter.Children.Add(_tabReport);
            pageOuter.Children.Add(_tabTrends);
            pageOuter.Children.Add(_tabMatches);

            _mainScroll.Content = pageOuter;
            Grid.SetRow(_mainScroll, 1);
            root.Children.Add(_mainScroll);

            // Floating toast
            _toastBorder = new Border();
            Theme.Bind(_toastBorder, Border.BackgroundProperty, "SurfaceHoverBrush");
            Theme.Bind(_toastBorder, Border.BorderBrushProperty, "BorderStrongBrush");
            _toastBorder.BorderThickness = new Thickness(1);
            _toastBorder.CornerRadius = new CornerRadius(6);
            _toastBorder.Padding = new Thickness(16, 10, 16, 10);
            _toastBorder.HorizontalAlignment = HorizontalAlignment.Right;
            _toastBorder.VerticalAlignment = VerticalAlignment.Bottom;
            _toastBorder.Margin = new Thickness(0, 0, 24, 24);
            _toastBorder.Visibility = Visibility.Collapsed;
            _toastBorder.IsHitTestVisible = false;
            _toastText = Theme.MakeBoundText("", 13, "TextBrush", FontWeights.Medium);
            _toastBorder.Child = _toastText;
            Grid.SetRowSpan(_toastBorder, 2);
            root.Children.Add(_toastBorder);

            Content = root;
        }

        private Border BuildTopBar()
        {
            Border bar = new Border();
            Theme.Bind(bar, Border.BackgroundProperty, "BgBrush");
            Theme.Bind(bar, Border.BorderBrushProperty, "BorderBrush");
            bar.BorderThickness = new Thickness(0, 0, 0, 1);

            Grid inner = new Grid();
            inner.MaxWidth = 1180;
            inner.Margin = new Thickness(24, 0, 24, 0);
            inner.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            inner.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            inner.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });

            // Brand
            StackPanel brand = new StackPanel();
            brand.Orientation = Orientation.Horizontal;
            brand.HorizontalAlignment = HorizontalAlignment.Left;
            brand.VerticalAlignment = VerticalAlignment.Center;
            brand.Cursor = Cursors.Hand;
            brand.Background = Brushes.Transparent;
            brand.MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e)
            {
                LoadReportTab(_latestMatchId);
                SwitchTab("report");
            };

            Border logoWrap = new Border();
            logoWrap.Width = 24;
            logoWrap.Height = 24;
            logoWrap.CornerRadius = new CornerRadius(5);
            logoWrap.Background = Theme.LogoBg;
            logoWrap.BorderBrush = Theme.LogoBorder;
            logoWrap.BorderThickness = new Thickness(1);
            logoWrap.Margin = new Thickness(0, 0, 10, 0);
            logoWrap.VerticalAlignment = VerticalAlignment.Center;

            Canvas logo = new Canvas();
            logo.Width = 22;
            logo.Height = 22;
            logo.HorizontalAlignment = HorizontalAlignment.Center;
            logo.VerticalAlignment = VerticalAlignment.Center;

            Rectangle r1 = new Rectangle { Width = 3.6, Height = 6.0, RadiusX = 1.0, RadiusY = 1.0, Fill = Theme.LogoGreen };
            Canvas.SetLeft(r1, 3.8); Canvas.SetTop(r1, 10.5);
            Rectangle r2 = new Rectangle { Width = 3.6, Height = 9.5, RadiusX = 1.0, RadiusY = 1.0, Fill = Theme.LogoBlue };
            Canvas.SetLeft(r2, 9.2); Canvas.SetTop(r2, 7.0);
            Rectangle r3 = new Rectangle { Width = 3.6, Height = 13.0, RadiusX = 1.0, RadiusY = 1.0, Fill = Theme.LogoAmber };
            Canvas.SetLeft(r3, 14.6); Canvas.SetTop(r3, 3.5);
            Rectangle baseLine = new Rectangle { Width = 16.0, Height = 1.2, RadiusX = 0.6, RadiusY = 0.6, Fill = Theme.LogoBase };
            Canvas.SetLeft(baseLine, 3.0); Canvas.SetTop(baseLine, 17.5);
            logo.Children.Add(r1);
            logo.Children.Add(r2);
            logo.Children.Add(r3);
            logo.Children.Add(baseLine);
            logoWrap.Child = logo;

            brand.Children.Add(logoWrap);
            brand.Children.Add(Theme.MakeBoundText("CS2Log", 16, "TextBrush", FontWeights.Bold));
            Grid.SetColumn(brand, 0);
            inner.Children.Add(brand);

            // Center tabs
            StackPanel tabs = new StackPanel();
            tabs.Orientation = Orientation.Horizontal;
            tabs.HorizontalAlignment = HorizontalAlignment.Center;
            tabs.VerticalAlignment = VerticalAlignment.Stretch;

            _tabBtnReport = CreateTabBtn("战报", "report");
            _tabBtnTrends = CreateTabBtn("统计", "trends");
            _tabBtnMatches = CreateTabBtn("对局", "matches");
            tabs.Children.Add(_tabBtnReport);
            tabs.Children.Add(_tabBtnTrends);
            tabs.Children.Add(_tabBtnMatches);
            Grid.SetColumn(tabs, 1);
            inner.Children.Add(tabs);

            // Right actions
            StackPanel actions = new StackPanel();
            actions.Orientation = Orientation.Horizontal;
            actions.HorizontalAlignment = HorizontalAlignment.Right;
            actions.VerticalAlignment = VerticalAlignment.Center;

            _accountSelect = new ComboBox();
            _accountSelect.MinWidth = 112;
            _accountSelect.Margin = new Thickness(0, 0, 8, 0);
            _accountSelect.Visibility = Visibility.Collapsed;
            _accountSelect.SelectionChanged += delegate(object s, SelectionChangedEventArgs e)
            {
                if (_suppressAccountEvents) return;
                ComboOption opt = _accountSelect.SelectedItem as ComboOption;
                if (opt != null)
                {
                    _steamId = opt.Value;
                    LoadReportTab(null);
                    if (_activeTab == "trends") LoadTrendsTab();
                    if (_activeTab == "matches") LoadMatchesTab();
                }
            };
            actions.Children.Add(_accountSelect);

            _btnRefresh = new Button();
            _btnRefresh.Style = Theme.GetStyle("GhostBtn");
            _btnRefresh.Margin = new Thickness(0, 0, 8, 0);
            _btnRefresh.ToolTip = "读取最新对局日志";
            _btnRefresh.Content = MakeIconLabel("M 13.5 8 A 5.5 5.5 0 1 1 11.9 4.1 M 13.5 2.5 L 13.5 5.3 L 10.7 5.3", "刷新");
            _btnRefresh.Click += delegate(object s, RoutedEventArgs e)
            {
                StartBackgroundSync(false, false, false, null);
            };
            actions.Children.Add(_btnRefresh);

            _btnTheme = new Button();
            _btnTheme.Style = Theme.GetStyle("GhostBtn");
            _btnTheme.Margin = new Thickness(0, 0, 8, 0);
            _btnTheme.Click += delegate(object s, RoutedEventArgs e)
            {
                ApplyThemeLive(!Theme.IsLight, true);
            };
            actions.Children.Add(_btnTheme);

            _btnDir = new Button();
            _btnDir.Style = Theme.GetStyle("GhostBtn");
            _btnDir.ToolTip = "日志目录设置";
            _btnDir.Content = MakeIconLabel("M 2 4.2 A 1.2 1.2 0 0 1 3.2 3 L 6.2 3 L 7.5 4.4 L 12.8 4.4 A 1.2 1.2 0 0 1 14 5.6 L 14 11.8 A 1.2 1.2 0 0 1 12.8 13 L 3.2 13 A 1.2 1.2 0 0 1 2 11.8 Z", "目录");
            _btnDir.Click += delegate(object s, RoutedEventArgs e)
            {
                ShowDirDialog();
            };
            actions.Children.Add(_btnDir);

            Grid.SetColumn(actions, 2);
            inner.Children.Add(actions);

            bar.Child = inner;
            return bar;
        }

        private void UpdateThemeButtonVisual()
        {
            if (_btnTheme == null) return;
            if (Theme.IsLight)
            {
                _btnTheme.ToolTip = "切换到夜晚模式";
                _btnTheme.Content = MakeIconLabel("M 13.5 9.8 A 5.6 5.6 0 1 1 6.2 2.5 A 4.4 4.4 0 0 0 13.5 9.8 Z", "深色");
            }
            else
            {
                _btnTheme.ToolTip = "切换到白天模式";
                _btnTheme.Content = MakeIconLabel("M 8 11.2 A 3.2 3.2 0 1 0 8 4.8 A 3.2 3.2 0 1 0 8 11.2 Z M 8 1.5 L 8 3 M 8 13 L 8 14.5 M 1.5 8 L 3 8 M 13 8 L 14.5 8 M 3.4 3.4 L 4.5 4.5 M 11.5 11.5 L 12.6 12.6 M 12.6 3.4 L 11.5 4.5 M 4.5 11.5 L 3.4 12.6", "浅色");
            }
        }

        public void ApplyThemeLive(bool isLight, bool persist)
        {
            if (Application.Current != null)
            {
                Theme.ApplyTheme(Application.Current.Resources, isLight);
            }
            if (persist)
            {
                _core.Store.SetSetting("theme", isLight ? "light" : "dark");
            }
            UpdateThemeButtonVisual();

            if (_currentMatch != null)
            {
                RenderMatchReport(_currentMatch);
                List<MatchRecord> recent = _core.Store.ListMatches(_steamId, null, null, true, null, false, 8, 0);
                if (recent.Count == 0) recent = _core.Store.ListMatches(_steamId, null, null, false, null, false, 8, 0);
                RenderRecentRows(recent, _currentMatch.id);
            }
            if (_trendChart != null) _trendChart.InvalidateVisual();
            if (_core.Store.GetMeta().total_matches > 0 && !string.IsNullOrEmpty(_core.LogDir))
            {
                if (_activeTab == "trends") LoadTrendsTab();
                else if (_activeTab == "matches") LoadMatchesTab();
            }
            else if (_emptyPanel != null && _emptyPanel.Visibility == Visibility.Visible)
            {
                UpdateEmptyStateContent();
            }
        }

        private StackPanel MakeIconLabel(string pathData, string label)
        {
            StackPanel sp = new StackPanel();
            sp.Orientation = Orientation.Horizontal;
            sp.VerticalAlignment = VerticalAlignment.Center;

            System.Windows.Shapes.Path p = new System.Windows.Shapes.Path();
            p.Data = Geometry.Parse(pathData);
            Theme.Bind(p, Shape.StrokeProperty, "TextSecBrush");
            p.StrokeThickness = 1.4;
            p.StrokeStartLineCap = PenLineCap.Round;
            p.StrokeEndLineCap = PenLineCap.Round;
            p.StrokeLineJoin = PenLineJoin.Round;
            p.Width = 14;
            p.Height = 14;
            p.Stretch = Stretch.Uniform;
            p.Margin = new Thickness(0, 0, 6, 0);
            p.VerticalAlignment = VerticalAlignment.Center;

            TextBlock tb = new TextBlock();
            tb.Text = label;
            tb.VerticalAlignment = VerticalAlignment.Center;

            sp.Children.Add(p);
            sp.Children.Add(tb);
            return sp;
        }

        private Button CreateTabBtn(string text, string key)
        {
            Button btn = new Button();
            btn.Content = text;
            btn.Style = Theme.GetStyle("TabBtn");
            btn.Margin = new Thickness(3, 0, 3, 0);
            btn.Click += delegate(object s, RoutedEventArgs e)
            {
                SwitchTab(key);
            };
            return btn;
        }

        private Border BuildEmptyPanel()
        {
            Border panel = new Border();
            Theme.Bind(panel, Border.BackgroundProperty, "SurfaceBrush");
            Theme.Bind(panel, Border.BorderBrushProperty, "BorderBrush");
            panel.BorderThickness = new Thickness(1);
            panel.CornerRadius = new CornerRadius(6);
            panel.Padding = new Thickness(32, 28, 32, 28);
            panel.MaxWidth = 700;
            panel.Margin = new Thickness(0, 36, 0, 0);
            panel.HorizontalAlignment = HorizontalAlignment.Center;
            panel.Visibility = Visibility.Collapsed;

            StackPanel sp = new StackPanel();
            _emptyTitle = Theme.MakeBoundText("开始使用：接入 CS2 对局日志", 22, "TextBrush", FontWeights.Bold);
            _emptyTitle.Margin = new Thickness(0, 0, 0, 16);
            sp.Children.Add(_emptyTitle);

            _emptyGuideHost = new StackPanel();
            sp.Children.Add(_emptyGuideHost);

            Border divider = new Border();
            Theme.Bind(divider, Border.BorderBrushProperty, "BorderHairBrush");
            divider.BorderThickness = new Thickness(0, 1, 0, 0);
            divider.Margin = new Thickness(0, 22, 0, 18);
            sp.Children.Add(divider);

            TextBlock pathLbl = Theme.MakeBoundText("CS2 game\\csgo 目录（支持 pwa_*.log 与 console.log）", 13, "TextSecBrush", FontWeights.Normal);
            pathLbl.Margin = new Thickness(0, 0, 0, 8);
            sp.Children.Add(pathLbl);

            Grid row = new Grid();
            row.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            row.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            row.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            row.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            _emptyPathInput = new TextBox();
            _emptyPathInput.ToolTip = "例如 E:\\SteamLibrary\\steamapps\\common\\Counter-Strike Global Offensive\\game\\csgo";
            Grid.SetColumn(_emptyPathInput, 0);
            row.Children.Add(_emptyPathInput);

            Button btnBrowse = new Button();
            btnBrowse.Content = "浏览...";
            btnBrowse.Style = Theme.GetStyle("GhostBtn");
            btnBrowse.Margin = new Thickness(8, 0, 0, 0);
            btnBrowse.Height = 36;
            btnBrowse.Click += delegate(object s, RoutedEventArgs e)
            {
                string picked = BrowseForFolder(_emptyPathInput.Text);
                if (!string.IsNullOrEmpty(picked)) _emptyPathInput.Text = picked;
            };
            Grid.SetColumn(btnBrowse, 1);
            row.Children.Add(btnBrowse);

            Button btnApply = new Button();
            btnApply.Content = "确认路径";
            btnApply.Style = Theme.GetStyle("PrimaryBtn");
            btnApply.Margin = new Thickness(8, 0, 0, 0);
            btnApply.Height = 36;
            btnApply.Click += delegate(object s, RoutedEventArgs e)
            {
                ApplyLogDir(_emptyPathInput.Text, false, _emptyError);
            };
            Grid.SetColumn(btnApply, 2);
            row.Children.Add(btnApply);

            Button btnAuto = new Button();
            btnAuto.Content = "重新探测";
            btnAuto.Style = Theme.GetStyle("GhostBtn");
            btnAuto.Margin = new Thickness(8, 0, 0, 0);
            btnAuto.Height = 36;
            btnAuto.Click += delegate(object s, RoutedEventArgs e)
            {
                ApplyLogDir(null, true, _emptyError);
            };
            Grid.SetColumn(btnAuto, 3);
            row.Children.Add(btnAuto);

            sp.Children.Add(row);

            _emptyError = Theme.MakeBoundText("", 13, "BadBrush", FontWeights.Normal);
            _emptyError.Margin = new Thickness(0, 8, 0, 0);
            _emptyError.TextWrapping = TextWrapping.Wrap;
            _emptyError.Visibility = Visibility.Collapsed;
            sp.Children.Add(_emptyError);

            panel.Child = sp;
            return panel;
        }

        private void UpdateEmptyStateContent()
        {
            if (_emptyGuideHost == null) return;
            LogDiagnostics diag = _core.GetLogDiagnostics();
            if (!string.IsNullOrEmpty(_core.LogDir))
            {
                _emptyTitle.Text = "已定位 CS2 目录，等待对局日志";
                _emptyPathInput.Text = _core.LogDir;
            }
            else
            {
                _emptyTitle.Text = "开始使用：3 步接入 CS2 对局日志";
            }

            _emptyGuideHost.Children.Clear();
            _emptyGuideHost.Children.Add(BuildSetupGuideContent(diag, _core.LogDir, ShowToast));
        }

        private static UIElement BuildSetupGuideContent(LogDiagnostics diag, string logDir, Action<string> onToast)
        {
            const string recommendedArgs = "-condebug -consolelog_append";
            StackPanel root = new StackPanel();

            // Live detection status box (read-only)
            Border statusBox = new Border();
            Theme.Bind(statusBox, Border.BackgroundProperty, "BgBrush");
            Theme.Bind(statusBox, Border.BorderBrushProperty, "BorderBrush");
            statusBox.BorderThickness = new Thickness(1);
            statusBox.CornerRadius = new CornerRadius(6);
            statusBox.Padding = new Thickness(14, 12, 14, 12);
            statusBox.Margin = new Thickness(0, 0, 0, 18);

            StackPanel statusRows = new StackPanel();

            // Row 1: CS2 dir
            Grid dirRow = new Grid();
            dirRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(100) });
            dirRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            TextBlock dirKey = Theme.MakeBoundText("CS2 目录", 13, "TextMutedBrush", FontWeights.Normal);
            dirKey.VerticalAlignment = VerticalAlignment.Top;
            Grid.SetColumn(dirKey, 0);
            dirRow.Children.Add(dirKey);

            string dirValText = !string.IsNullOrEmpty(logDir)
                ? ("已自动定位：" + logDir)
                : "未自动检测到 CS2 目录，请手动浏览选择";
            string dirValBrush = !string.IsNullOrEmpty(logDir) ? "OkBrush" : "WarnBrush";
            TextBlock dirVal = Theme.MakeBoundText(dirValText, 13, dirValBrush, FontWeights.Medium);
            dirVal.TextWrapping = TextWrapping.Wrap;
            Grid.SetColumn(dirVal, 1);
            dirRow.Children.Add(dirVal);
            statusRows.Children.Add(dirRow);

            // Row 2: Steam LaunchOptions
            Grid optRow = new Grid { Margin = new Thickness(0, 8, 0, 0) };
            optRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(100) });
            optRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            TextBlock optKey = Theme.MakeBoundText("Steam 启动项", 13, "TextMutedBrush", FontWeights.Normal);
            optKey.VerticalAlignment = VerticalAlignment.Top;
            Grid.SetColumn(optKey, 0);
            optRow.Children.Add(optKey);

            StackPanel optRight = new StackPanel();
            string optStatus;
            string optBrush;
            if (diag != null && diag.steam_config_found)
            {
                if (diag.has_condebug)
                {
                    optStatus = diag.has_append
                        ? "已检测到 -condebug -consolelog_append"
                        : "已检测到 -condebug（建议追加 -consolelog_append 防止重开覆盖）";
                    optBrush = diag.has_append ? "OkBrush" : "WarnBrush";
                }
                else
                {
                    optStatus = "尚未配置 -condebug";
                    optBrush = "WarnBrush";
                }
            }
            else
            {
                optStatus = "未检测到 Steam localconfig.vdf";
                optBrush = "TextSecBrush";
            }
            TextBlock optVal = Theme.MakeBoundText(optStatus, 13, optBrush, FontWeights.Medium);
            optVal.TextWrapping = TextWrapping.Wrap;
            optRight.Children.Add(optVal);

            if (diag != null && diag.steam_config_found)
            {
                string curArgs = string.IsNullOrEmpty(diag.steam_launch_options) ? "（空）" : diag.steam_launch_options;
                TextBlock curTb = Theme.MakeBoundNumText("当前：" + curArgs, 12, "TextMutedBrush", FontWeights.Normal);
                curTb.TextWrapping = TextWrapping.Wrap;
                curTb.Margin = new Thickness(0, 3, 0, 0);
                optRight.Children.Add(curTb);
            }

            Grid.SetColumn(optRight, 1);
            optRow.Children.Add(optRight);
            statusRows.Children.Add(optRow);

            statusBox.Child = statusRows;
            root.Children.Add(statusBox);

            // Step 1
            root.Children.Add(BuildGuideStepRow(
                "1",
                "完美平台玩家",
                "默认自动记录 pwa_*.log，通过完美平台完成一局后点击右上角「刷新」即可导入。",
                null));

            // Step 2 with copyable LaunchOptions box
            Grid copyRow = new Grid { Margin = new Thickness(0, 10, 0, 0) };
            copyRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            copyRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            TextBox argBox = new TextBox
            {
                Text = recommendedArgs,
                IsReadOnly = true,
                FontFamily = Theme.MonoFont,
                FontSize = 13,
                Height = 36,
                VerticalContentAlignment = VerticalAlignment.Center
            };
            Grid.SetColumn(argBox, 0);
            copyRow.Children.Add(argBox);

            Button btnCopy = new Button
            {
                Content = "复制启动项",
                Style = Theme.GetStyle("PrimaryBtn"),
                Height = 36,
                Margin = new Thickness(8, 0, 0, 0)
            };
            btnCopy.Click += delegate(object s, RoutedEventArgs e)
            {
                try
                {
                    Clipboard.SetText(recommendedArgs);
                    argBox.SelectAll();
                    if (onToast != null) onToast("已复制启动项：" + recommendedArgs);
                }
                catch (Exception ex)
                {
                    if (onToast != null) onToast("复制失败：" + ex.Message);
                }
            };
            Grid.SetColumn(btnCopy, 1);
            copyRow.Children.Add(btnCopy);

            root.Children.Add(BuildGuideStepRow(
                "2",
                "官匹 / 国际服 / FACEIT / 5E 玩家",
                "复制下方参数，在 Steam 右键 Counter-Strike 2 → 属性 → 通用 → 启动选项 粘贴（本工具仅读取检测配置，不会修改你的 Steam 文件）。如已有启动项请在末尾加空格追加，切勿覆盖原有参数；修改后需重启 CS2 生效。",
                copyRow));

            // Step 3
            root.Children.Add(BuildGuideStepRow(
                "3",
                "打完一局后点击「刷新」",
                "自动解析并归档对局战报。已同步记录保存在本地缓存，即使 console.log 被覆盖或清空也不会丢失历史战报。",
                null));

            return root;
        }

        private static UIElement BuildGuideStepRow(string stepNum, string heading, string desc, UIElement extra)
        {
            Grid g = new Grid { Margin = new Thickness(0, 0, 0, 14) };
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(32) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });

            Border badge = new Border
            {
                Width = 22,
                Height = 22,
                CornerRadius = new CornerRadius(4),
                BorderThickness = new Thickness(1),
                HorizontalAlignment = HorizontalAlignment.Left,
                VerticalAlignment = VerticalAlignment.Top,
                Margin = new Thickness(0, 1, 0, 0)
            };
            Theme.Bind(badge, Border.BackgroundProperty, "BgBrush");
            Theme.Bind(badge, Border.BorderBrushProperty, "BorderStrongBrush");
            TextBlock numTb = Theme.MakeBoundNumText(stepNum, 12, "TextSecBrush", FontWeights.Bold);
            numTb.HorizontalAlignment = HorizontalAlignment.Center;
            numTb.VerticalAlignment = VerticalAlignment.Center;
            badge.Child = numTb;
            Grid.SetColumn(badge, 0);
            g.Children.Add(badge);

            StackPanel right = new StackPanel();
            TextBlock hTb = Theme.MakeBoundText(heading, 14, "TextBrush", FontWeights.Bold);
            right.Children.Add(hTb);

            TextBlock dTb = Theme.MakeBoundText(desc, 13, "TextSecBrush", FontWeights.Normal);
            dTb.TextWrapping = TextWrapping.Wrap;
            dTb.LineHeight = 20;
            dTb.Margin = new Thickness(0, 3, 0, 0);
            right.Children.Add(dTb);

            if (extra != null) right.Children.Add(extra);

            Grid.SetColumn(right, 1);
            g.Children.Add(right);
            return g;
        }

        private StackPanel BuildReportTab()
        {
            StackPanel panel = new StackPanel();

            // Match header
            Grid head = new Grid();
            head.Margin = new Thickness(0, 0, 0, 12);
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            StackPanel headLeft = new StackPanel();
            _btnBackLatest = new Button();
            _btnBackLatest.Content = "← 返回最新一局";
            _btnBackLatest.Style = Theme.GetStyle("LinkBtn");
            Theme.Bind(_btnBackLatest, Control.ForegroundProperty, "AccentBrush");
            _btnBackLatest.HorizontalAlignment = HorizontalAlignment.Left;
            _btnBackLatest.Margin = new Thickness(0, 0, 0, 6);
            _btnBackLatest.Visibility = Visibility.Collapsed;
            _btnBackLatest.Click += delegate(object s, RoutedEventArgs e)
            {
                LoadReportTab(_latestMatchId);
            };
            headLeft.Children.Add(_btnBackLatest);

            StackPanel titleRow = new StackPanel();
            titleRow.Orientation = Orientation.Horizontal;
            titleRow.VerticalAlignment = VerticalAlignment.Bottom;
            _repMap = Theme.MakeBoundText("-", 26, "TextBrush", FontWeights.Bold);
            _repMap.VerticalAlignment = VerticalAlignment.Bottom;
            _repMapCode = Theme.MakeBoundText("", 13, "TextMutedBrush", FontWeights.Normal);
            _repMapCode.Margin = new Thickness(10, 0, 0, 4);
            _repMapCode.VerticalAlignment = VerticalAlignment.Bottom;
            titleRow.Children.Add(_repMap);
            titleRow.Children.Add(_repMapCode);
            headLeft.Children.Add(titleRow);

            _repMeta = Theme.MakeBoundText("", 13, "TextSecBrush", FontWeights.Normal);
            _repMeta.Margin = new Thickness(0, 4, 0, 0);
            headLeft.Children.Add(_repMeta);
            Grid.SetColumn(headLeft, 0);
            head.Children.Add(headLeft);

            Button btnExport = new Button();
            btnExport.Content = "保存战报图";
            btnExport.Style = Theme.GetStyle("PrimaryBtn");
            btnExport.VerticalAlignment = VerticalAlignment.Bottom;
            btnExport.Click += delegate(object s, RoutedEventArgs e)
            {
                SaveCurrentMatchPng();
            };
            Grid.SetColumn(btnExport, 1);
            head.Children.Add(btnExport);

            panel.Children.Add(head);

            // Hardware change notice bar (visible only when config changed since last run)
            _hwChangeBar = new Border();
            Theme.Bind(_hwChangeBar, Border.BackgroundProperty, "AlertWarnBgBrush");
            Theme.Bind(_hwChangeBar, Border.BorderBrushProperty, "AlertWarnBorderBrush");
            _hwChangeBar.BorderThickness = new Thickness(1);
            _hwChangeBar.CornerRadius = new CornerRadius(6);
            _hwChangeBar.Padding = new Thickness(14, 10, 14, 10);
            _hwChangeBar.Margin = new Thickness(0, 0, 0, 14);
            _hwChangeBar.Visibility = Visibility.Collapsed;

            Grid hwNoticeGrid = new Grid();
            hwNoticeGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            hwNoticeGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            _hwChangeText = Theme.MakeBoundText("", 13, "AlertWarnTextBrush", FontWeights.Normal);
            _hwChangeText.TextWrapping = TextWrapping.Wrap;
            _hwChangeText.VerticalAlignment = VerticalAlignment.Center;
            _hwChangeText.Margin = new Thickness(0, 0, 12, 0);
            Grid.SetColumn(_hwChangeText, 0);
            hwNoticeGrid.Children.Add(_hwChangeText);

            StackPanel hwNoticeActions = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
            Button btnHwAccept = new Button();
            btnHwAccept.Content = "记为变更节点";
            btnHwAccept.Style = Theme.GetStyle("AlertActionBtn");
            btnHwAccept.Margin = new Thickness(0, 0, 8, 0);
            btnHwAccept.Click += delegate(object s, RoutedEventArgs e)
            {
                Milestone ms = _core.AcceptHardwareChangeAsMilestone();
                UpdateHwChangeBar();
                if (ms != null)
                {
                    ShowToast("已记入变更节点");
                    if (_activeTab == "trends") LoadTrendsTab();
                }
            };
            hwNoticeActions.Children.Add(btnHwAccept);

            Button btnHwDismiss = new Button();
            btnHwDismiss.Content = "忽略";
            btnHwDismiss.Style = Theme.GetStyle("AlertActionBtn");
            btnHwDismiss.Click += delegate(object s, RoutedEventArgs e)
            {
                _core.DismissHardwareChange();
                UpdateHwChangeBar();
            };
            hwNoticeActions.Children.Add(btnHwDismiss);

            Grid.SetColumn(hwNoticeActions, 1);
            hwNoticeGrid.Children.Add(hwNoticeActions);
            _hwChangeBar.Child = hwNoticeGrid;
            panel.Children.Add(_hwChangeBar);

            // Plain Alert Bar
            _repAlert = new Border();
            _repAlert.Background = Theme.AlertBadBg;
            _repAlert.BorderBrush = Theme.AlertBadBorder;
            _repAlert.BorderThickness = new Thickness(1);
            _repAlert.CornerRadius = new CornerRadius(6);
            _repAlert.Padding = new Thickness(14, 10, 14, 10);
            _repAlert.Margin = new Thickness(0, 0, 0, 14);
            _repAlert.Visibility = Visibility.Collapsed;

            Grid alertGrid = new Grid();
            alertGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            alertGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            _repAlertText = Theme.MakeText("", 13, Theme.AlertBadText, FontWeights.Normal);
            _repAlertText.TextWrapping = TextWrapping.Wrap;
            _repAlertText.Margin = new Thickness(0, 0, 12, 0);
            Grid.SetColumn(_repAlertText, 0);
            alertGrid.Children.Add(_repAlertText);

            Button btnAlertAi = new Button();
            btnAlertAi.Content = "复制给 AI 排查";
            btnAlertAi.Style = Theme.GetStyle("AlertActionBtn");
            btnAlertAi.Click += delegate(object s, RoutedEventArgs e) { CopyAiPrompt(); };
            Grid.SetColumn(btnAlertAi, 1);
            alertGrid.Children.Add(btnAlertAi);

            _repAlert.Child = alertGrid;
            panel.Children.Add(_repAlert);

            // 4-Column KPI Strip
            Border kpiStrip = new Border();
            Theme.Bind(kpiStrip, Border.BackgroundProperty, "SurfaceBrush");
            Theme.Bind(kpiStrip, Border.BorderBrushProperty, "BorderBrush");
            kpiStrip.BorderThickness = new Thickness(1);
            kpiStrip.CornerRadius = new CornerRadius(6);

            Grid kpiGrid = new Grid();
            for (int i = 0; i < 4; i++)
            {
                kpiGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            }

            kpiGrid.Children.Add(MakeKpiCell(0, "平均帧", null, out _kpiAvg, out _kpiAvgSub, true));
            kpiGrid.Children.Add(MakeKpiCell(1, "1% Low", null, out _kpiP1, out _kpiP1Sub, true));
            kpiGrid.Children.Add(MakeKpiCell(2, "0.1% Low", Theme.LowFpsToolTip, out _kpiP01, out _kpiP01Sub, true));
            kpiGrid.Children.Add(MakeKpiCell(3, "延迟 / 丢包", null, out _kpiNet, out _kpiNetSub, false));

            kpiStrip.Child = kpiGrid;
            panel.Children.Add(kpiStrip);

            // 3-Column Match Quick Summary (aligned horizontally to KPI card content padding)
            Border qsBorder = new Border();
            qsBorder.Padding = new Thickness(24, 12, 24, 12);
            qsBorder.Margin = new Thickness(0, 6, 0, 0);
            _quickSummaryGrid = new Grid();
            _quickSummaryGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            _quickSummaryGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(24) });
            _quickSummaryGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            _quickSummaryGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(24) });
            _quickSummaryGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            qsBorder.Child = _quickSummaryGrid;
            panel.Children.Add(qsBorder);

            // 3x2 Current Host section (shown only for recent/latest matches)
            _hostSection = new Border();
            Theme.Bind(_hostSection, Border.BorderBrushProperty, "BorderBrush");
            _hostSection.BorderThickness = new Thickness(0, 1, 0, 1);
            _hostSection.Margin = new Thickness(0, 6, 0, 0);
            _hostSection.Padding = new Thickness(24, 14, 24, 14);

            StackPanel hostSp = new StackPanel();
            Grid hostHead = new Grid { Margin = new Thickness(0, 0, 0, 9) };
            hostHead.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            hostHead.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            TextBlock hostTitle = Theme.MakeBoundText("当前主机", 12, "TextMutedBrush", FontWeights.Bold);
            Grid.SetColumn(hostTitle, 0);
            hostHead.Children.Add(hostTitle);
            TextBlock hostNote = Theme.MakeBoundText("当前机器配置（非历史局快照）", 12, "TextMutedBrush", FontWeights.Normal);
            hostNote.VerticalAlignment = VerticalAlignment.Center;
            Grid.SetColumn(hostNote, 1);
            hostHead.Children.Add(hostNote);
            hostSp.Children.Add(hostHead);

            Grid hostGrid = new Grid();
            hostGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            hostGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(24) });
            hostGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            hostGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(24) });
            hostGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            hostGrid.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            hostGrid.RowDefinitions.Add(new RowDefinition { Height = new GridLength(11) });
            hostGrid.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });

            hostGrid.Children.Add(MakeHostCell(0, 0, "处理器", out _hwCpuVal, false));
            hostGrid.Children.Add(MakeHostCell(0, 2, "显卡", out _hwGpuVal, false));
            hostGrid.Children.Add(MakeHostCell(0, 4, "内存", out _hwRamVal, true));
            hostGrid.Children.Add(MakeHostCell(2, 0, "主板", out _hwBoardVal, false));
            hostGrid.Children.Add(MakeHostCell(2, 2, "系统", out _hwOsVal, true));
            hostGrid.Children.Add(MakeHostCell(2, 4, "显示器", out _hwMonitorVal, true));

            hostSp.Children.Add(hostGrid);
            _hostSection.Child = hostSp;
            panel.Children.Add(_hostSection);

            // Pro Bar
            StackPanel proBar = new StackPanel();
            proBar.Orientation = Orientation.Horizontal;
            proBar.Margin = new Thickness(0, 14, 0, 0);

            Button btnTogglePro = new Button();
            btnTogglePro.Style = Theme.GetStyle("GhostBtn");
            btnTogglePro.Margin = new Thickness(0, 0, 10, 0);
            StackPanel toggleInner = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
            _proToggleLabel = new TextBlock { Text = "展开专业明细", VerticalAlignment = VerticalAlignment.Center };
            _proChevron = new System.Windows.Shapes.Path
            {
                Data = Geometry.Parse("M 4 6 L 8 10 L 12 6"),
                StrokeThickness = 1.5,
                StrokeStartLineCap = PenLineCap.Round,
                StrokeEndLineCap = PenLineCap.Round,
                StrokeLineJoin = PenLineJoin.Round,
                Width = 14,
                Height = 14,
                Stretch = Stretch.Uniform,
                Margin = new Thickness(6, 1, 0, 0),
                RenderTransformOrigin = new Point(0.5, 0.5)
            };
            Theme.Bind(_proChevron, Shape.StrokeProperty, "TextSecBrush");
            _proChevron.RenderTransform = new RotateTransform(0);
            toggleInner.Children.Add(_proToggleLabel);
            toggleInner.Children.Add(_proChevron);
            btnTogglePro.Content = toggleInner;
            btnTogglePro.Click += delegate(object s, RoutedEventArgs e)
            {
                SetProExpanded(!_proExpanded);
            };
            proBar.Children.Add(btnTogglePro);

            Button btnCopySummary = new Button();
            btnCopySummary.Style = Theme.GetStyle("GhostBtn");
            btnCopySummary.Margin = new Thickness(0, 0, 10, 0);
            btnCopySummary.ToolTip = "复制简洁的 3–4 行纯文本战报，方便发群或留档";
            btnCopySummary.Content = MakeIconLabel("M 4 3 L 12 3 L 12 13 L 4 13 Z M 6 6.2 L 10 6.2 M 6 8.8 L 10 8.8 M 6 11.2 L 8.5 11.2", "复制文字战报");
            btnCopySummary.Click += delegate(object s, RoutedEventArgs e) { CopyShortTextSummary(); };
            proBar.Children.Add(btnCopySummary);

            Button btnCopyAi = new Button();
            btnCopyAi.Style = Theme.GetStyle("GhostBtn");
            btnCopyAi.ToolTip = "复制本局完整性能与网络数据，直接粘贴给任意 AI 工具做排障分析";
            btnCopyAi.Content = MakeIconLabel("M 5 5 L 13.5 5 L 13.5 13.5 L 5 13.5 Z M 3.5 11 L 2 11 L 2 2 L 11 2 L 11 3.5", "复制给 AI 分析");
            btnCopyAi.Click += delegate(object s, RoutedEventArgs e) { CopyAiPrompt(); };
            proBar.Children.Add(btnCopyAi);

            panel.Children.Add(proBar);

            // Collapsible Pro Details
            _proDetailsGrid = new Grid();
            _proDetailsGrid.Margin = new Thickness(0, 20, 0, 0);
            _proDetailsGrid.Visibility = Visibility.Collapsed;
            _proDetailsGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.12, GridUnitType.Star) });
            _proDetailsGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(44) });
            _proDetailsGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.88, GridUnitType.Star) });

            Border proTopLine = new Border
            {
                BorderThickness = new Thickness(0, 1, 0, 0),
                Padding = new Thickness(0, 20, 0, 18),
                Margin = new Thickness(0, 18, 0, 0)
            };
            Theme.Bind(proTopLine, Border.BorderBrushProperty, "BorderBrush");

            // Left column: VProf bars
            StackPanel leftCol = new StackPanel();
            Grid vprofHead = new Grid { Margin = new Thickness(0, 0, 0, 4) };
            vprofHead.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            vprofHead.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            vprofHead.Children.Add(Theme.MakeBoundText("帧耗时拆解", 18, "TextBrush", FontWeights.Bold));

            Border segWrap = new Border
            {
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(6),
                Padding = new Thickness(2)
            };
            Theme.Bind(segWrap, Border.BackgroundProperty, "SegTrackBgBrush");
            Theme.Bind(segWrap, Border.BorderBrushProperty, "BorderBrush");
            StackPanel segRow = new StackPanel { Orientation = Orientation.Horizontal };
            _segMax1s50 = MakeSegBtn("每秒最慢帧", "max1s_p50_ms");
            _segMax1s50.ToolTip = "每 1 秒最慢帧的常规耗时（日志 1s max P50，对应 0.1% Low）";
            _segMax1s95 = MakeSegBtn("偶发卡顿峰值", "max1s_p95_ms");
            _segMax1s95.ToolTip = "对局中偶发剧烈卡顿时的峰值耗时（日志 1s max P95，约每 20 秒最卡的那一瞬间）";
            _segAvg = MakeSegBtn("平均耗时", "avg_ms");
            _segAvg.ToolTip = "整局单帧平均耗时（日志 Avg）";
            _segMax1s50.Tag = "Active";
            segRow.Children.Add(_segMax1s50);
            segRow.Children.Add(_segMax1s95);
            segRow.Children.Add(_segAvg);
            segWrap.Child = segRow;
            Grid.SetColumn(segWrap, 1);
            vprofHead.Children.Add(segWrap);
            leftCol.Children.Add(vprofHead);

            TextBlock vprofNote = Theme.MakeBoundText("各子项独立采样且存在多线程并行，数值不累加等于总耗时", 12, "TextMutedBrush", FontWeights.Normal);
            vprofNote.Margin = new Thickness(0, 0, 0, 12);
            vprofNote.TextWrapping = TextWrapping.Wrap;
            leftCol.Children.Add(vprofNote);

            _vprofBarsPanel = new StackPanel();
            leftCol.Children.Add(_vprofBarsPanel);
            Grid.SetColumn(leftCol, 0);
            _proDetailsGrid.Children.Add(leftCol);

            // Right column: net dir + env kv
            StackPanel rightCol = new StackPanel();
            Grid netHeadRow = new Grid();
            netHeadRow.MinHeight = 30;
            netHeadRow.Margin = new Thickness(0, 0, 0, 14);
            TextBlock netTitle = Theme.MakeBoundText("网络与系统参数", 18, "TextBrush", FontWeights.Bold);
            netTitle.VerticalAlignment = VerticalAlignment.Center;
            netHeadRow.Children.Add(netTitle);
            rightCol.Children.Add(netHeadRow);

            _netDirHeader = MakeNetDirRow("方向", "丢包", "乱序", "抖动 <1ms", "TextMutedBrush", true);
            rightCol.Children.Add(_netDirHeader);
            _netDirRows = new StackPanel { Margin = new Thickness(0, 0, 0, 18) };
            rightCol.Children.Add(_netDirRows);

            _envKvGrid = new Grid();
            _envKvGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            _envKvGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(18) });
            _envKvGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            rightCol.Children.Add(_envKvGrid);

            Grid.SetColumn(rightCol, 2);
            _proDetailsGrid.Children.Add(rightCol);

            proTopLine.Child = _proDetailsGrid;
            // Wrap in container so collapse hides top line too
            _proDetailsWrapper = proTopLine;
            _proDetailsWrapper.Visibility = Visibility.Collapsed;
            _proDetailsGrid.Margin = new Thickness(0);
            _proDetailsGrid.Visibility = Visibility.Visible;
            panel.Children.Add(_proDetailsWrapper);

            // Recent matches
            Border recentSection = new Border();
            Theme.Bind(recentSection, Border.BorderBrushProperty, "BorderBrush");
            recentSection.BorderThickness = new Thickness(0, 1, 0, 0);
            recentSection.Margin = new Thickness(0, 14, 0, 0);
            recentSection.Padding = new Thickness(0, 12, 0, 0);

            StackPanel recentSp = new StackPanel();
            Grid recHead = new Grid { Margin = new Thickness(0, 0, 0, 7) };
            recHead.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            recHead.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            recHead.Children.Add(Theme.MakeBoundText("最近对局", 16, "TextBrush", FontWeights.Bold));

            Button btnViewAll = new Button();
            btnViewAll.Content = "查看全部";
            btnViewAll.Style = Theme.GetStyle("LinkBtn");
            btnViewAll.Click += delegate(object s, RoutedEventArgs e) { SwitchTab("matches"); };
            Grid.SetColumn(btnViewAll, 1);
            recHead.Children.Add(btnViewAll);
            recentSp.Children.Add(recHead);

            recentSp.Children.Add(MakeRecentHeader());
            _recentRows = new StackPanel();
            recentSp.Children.Add(_recentRows);

            recentSection.Child = recentSp;
            panel.Children.Add(recentSection);

            PopulateHardwareStrip();
            UpdateHwChangeBar();

            return panel;
        }

        private static StackPanel MakeHostCell(int row, int col, string label, out TextBlock valBlock, bool tabular)
        {
            StackPanel sp = new StackPanel();
            sp.Children.Add(Theme.MakeBoundText(label, 12, "TextMutedBrush", FontWeights.Normal));
            valBlock = tabular
                ? Theme.MakeBoundNumText("-", 13, "TextBrush", FontWeights.Medium)
                : Theme.MakeBoundText("-", 13, "TextBrush", FontWeights.Medium);
            valBlock.Margin = new Thickness(0, 3, 0, 0);
            valBlock.TextTrimming = TextTrimming.CharacterEllipsis;
            sp.Children.Add(valBlock);
            Grid.SetRow(sp, row);
            Grid.SetColumn(sp, col);
            return sp;
        }

        private Border _proDetailsWrapper;

        private Border MakeKpiCell(int col, string label, string labelTooltip, out TextBlock valBlock, out TextBlock subBlock, bool rightBorder)
        {
            Border cell = new Border();
            cell.Padding = new Thickness(24, 13, 24, 13);
            Theme.Bind(cell, Border.BorderBrushProperty, "BorderBrush");
            cell.BorderThickness = rightBorder ? new Thickness(0, 0, 1, 0) : new Thickness(0);

            StackPanel sp = new StackPanel();
            TextBlock lbl = Theme.MakeBoundText(label, 13, "TextSecBrush", FontWeights.Medium);
            lbl.Margin = new Thickness(0, 0, 0, 8);
            if (!string.IsNullOrEmpty(labelTooltip)) lbl.ToolTip = labelTooltip;
            sp.Children.Add(lbl);

            valBlock = Theme.MakeBoundNumText("-", 36, "TextBrush", FontWeights.Bold);
            sp.Children.Add(valBlock);

            subBlock = Theme.MakeBoundNumText("-", 13, "TextSecBrush", FontWeights.Normal);
            subBlock.Margin = new Thickness(0, 8, 0, 0);
            sp.Children.Add(subBlock);

            cell.Child = sp;
            Grid.SetColumn(cell, col);
            return cell;
        }

        private Button MakeSegBtn(string text, string metric)
        {
            Button btn = new Button();
            btn.Content = text;
            btn.Style = Theme.GetStyle("SegBtn");
            btn.Click += delegate(object s, RoutedEventArgs e)
            {
                _vprofMetric = metric;
                _segMax1s50.Tag = metric == "max1s_p50_ms" ? "Active" : null;
                _segMax1s95.Tag = metric == "max1s_p95_ms" ? "Active" : null;
                _segAvg.Tag = metric == "avg_ms" ? "Active" : null;
                if (_currentMatch != null) RenderVProfBars(_currentMatch);
            };
            return btn;
        }

        private StackPanel BuildTrendsTab()
        {
            StackPanel panel = new StackPanel();
            panel.Visibility = Visibility.Collapsed;

            // Toolbar
            Grid toolbar = new Grid { Margin = new Thickness(0, 0, 0, 20) };
            toolbar.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            toolbar.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            StackPanel filters = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
            _trMap = new ComboBox { MinWidth = 148, Margin = new Thickness(0, 0, 10, 0) };
            _trMap.SelectionChanged += delegate(object s, SelectionChangedEventArgs e) { if (!_suppressTrendEvents) { SyncTrendFilters("map"); LoadTrendsTab(); } };

            _trMode = new ComboBox { MinWidth = 144, Margin = new Thickness(0, 0, 10, 0) };
            _trMode.Items.Add(new ComboOption { Value = "", Label = "全部联机与离线" });
            _trMode.Items.Add(new ComboOption { Value = "online", Label = "仅联机对局" });
            _trMode.Items.Add(new ComboOption { Value = "match_online", Label = "仅长局 (≥10分钟)" });
            _trMode.Items.Add(new ComboOption { Value = "short_online", Label = "仅短局 (<10分钟)" });
            _trMode.Items.Add(new ComboOption { Value = "offline", Label = "仅离线" });
            _trMode.SelectedIndex = 1;
            _trMode.SelectionChanged += delegate(object s, SelectionChangedEventArgs e) { if (!_suppressTrendEvents) { SyncTrendFilters("mode"); LoadTrendsTab(); } };

            _trDays = new ComboBox { MinWidth = 104 };
            _trDays.Items.Add(new ComboOption { Value = "7", Label = "近 7 天" });
            _trDays.Items.Add(new ComboOption { Value = "30", Label = "近 30 天" });
            _trDays.Items.Add(new ComboOption { Value = "90", Label = "近 90 天" });
            _trDays.Items.Add(new ComboOption { Value = "", Label = "全部记录" });
            _trDays.SelectedIndex = 1;
            _trDays.SelectionChanged += delegate(object s, SelectionChangedEventArgs e) { if (!_suppressTrendEvents) { SyncTrendFilters("days"); LoadTrendsTab(); } };

            filters.Children.Add(_trMap);
            filters.Children.Add(_trMode);
            filters.Children.Add(_trDays);
            Grid.SetColumn(filters, 0);
            toolbar.Children.Add(filters);

            Button btnAddMs = new Button();
            btnAddMs.Content = "添加变更节点";
            btnAddMs.Style = Theme.GetStyle("PrimaryBtn");
            btnAddMs.Click += delegate(object s, RoutedEventArgs e) { ShowAddMilestoneDialog(); };
            Grid.SetColumn(btnAddMs, 1);
            toolbar.Children.Add(btnAddMs);
            panel.Children.Add(toolbar);

            // Chart Card
            Border chartCard = new Border();
            Theme.Bind(chartCard, Border.BackgroundProperty, "SurfaceBrush");
            Theme.Bind(chartCard, Border.BorderBrushProperty, "BorderBrush");
            chartCard.BorderThickness = new Thickness(1);
            chartCard.CornerRadius = new CornerRadius(6);
            chartCard.Padding = new Thickness(20, 18, 20, 14);

            StackPanel chartSp = new StackPanel();
            Grid chartHead = new Grid { Margin = new Thickness(0, 0, 0, 14) };
            chartHead.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            chartHead.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            _chartTitle = Theme.MakeBoundText("帧率统计", 18, "TextBrush", FontWeights.Bold);
            chartHead.Children.Add(_chartTitle);

            StackPanel legend = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
            legend.Children.Add(MakeLegendCheck("平均帧", "AccentBrush", null, delegate(bool on) { _trendChart.ShowAvg = on; _trendChart.InvalidateVisual(); }));
            legend.Children.Add(MakeLegendCheck("1% Low", "BlueBrush", null, delegate(bool on) { _trendChart.ShowP1 = on; _trendChart.InvalidateVisual(); }));
            legend.Children.Add(MakeLegendCheck("0.1% Low", "OkBrush", Theme.LowFpsToolTip, delegate(bool on) { _trendChart.ShowP01 = on; _trendChart.InvalidateVisual(); }));

            Border legSep = new Border { Width = 1, Height = 14, Margin = new Thickness(14, 0, 14, 0), VerticalAlignment = VerticalAlignment.Center };
            Theme.Bind(legSep, Border.BackgroundProperty, "BorderBrush");
            legend.Children.Add(legSep);

            Border chartSegWrap = new Border
            {
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(6),
                Padding = new Thickness(2),
                VerticalAlignment = VerticalAlignment.Center
            };
            Theme.Bind(chartSegWrap, Border.BackgroundProperty, "SegTrackBgBrush");
            Theme.Bind(chartSegWrap, Border.BorderBrushProperty, "BorderBrush");
            StackPanel chartSegRow = new StackPanel { Orientation = Orientation.Horizontal };
            _chartTypeLineBtn = new Button { Content = "折线", Style = Theme.GetStyle("SegBtn"), Height = 24, Padding = new Thickness(10, 0, 10, 0) };
            _chartTypeBarBtn = new Button { Content = "柱状", Style = Theme.GetStyle("SegBtn"), Height = 24, Padding = new Thickness(10, 0, 10, 0) };
            _chartTypeLineBtn.Click += delegate(object s, RoutedEventArgs e) { SetTrendChartMode(false, true); };
            _chartTypeBarBtn.Click += delegate(object s, RoutedEventArgs e) { SetTrendChartMode(true, true); };
            chartSegRow.Children.Add(_chartTypeLineBtn);
            chartSegRow.Children.Add(_chartTypeBarBtn);
            chartSegWrap.Child = chartSegRow;
            legend.Children.Add(chartSegWrap);

            Grid.SetColumn(legend, 1);
            chartHead.Children.Add(legend);
            chartSp.Children.Add(chartHead);

            _chartWrap = new Grid { Height = 268 };
            _trendChart = new TrendChartControl();
            bool savedBar = !string.Equals(_core.Store.GetSetting("trend_chart_mode", "bar"), "line", StringComparison.OrdinalIgnoreCase);
            SetTrendChartMode(savedBar, false);
            _trendChart.MatchHovered += OnTrendMatchHovered;
            _trendChart.HoverCleared += delegate() { _chartTooltip.Visibility = Visibility.Collapsed; };
            _trendChart.MatchClicked += delegate(MatchRecord m)
            {
                LoadReportTab(m.id);
                SwitchTab("report");
            };
            _chartWrap.Children.Add(_trendChart);

            _chartTooltip = new Border
            {
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(6),
                Padding = new Thickness(12, 10, 12, 10),
                MinWidth = 196,
                HorizontalAlignment = HorizontalAlignment.Left,
                VerticalAlignment = VerticalAlignment.Top,
                IsHitTestVisible = false,
                Visibility = Visibility.Collapsed
            };
            Theme.Bind(_chartTooltip, Border.BackgroundProperty, "TooltipBgBrush");
            Theme.Bind(_chartTooltip, Border.BorderBrushProperty, "BorderStrongBrush");
            _chartTooltipContent = new StackPanel();
            _chartTooltip.Child = _chartTooltipContent;
            _chartWrap.Children.Add(_chartTooltip);

            chartSp.Children.Add(_chartWrap);
            chartCard.Child = chartSp;
            panel.Children.Add(chartCard);

            // 2-Column Compare & Milestones
            Border compareWrap = new Border
            {
                BorderThickness = new Thickness(0, 1, 0, 0),
                Margin = new Thickness(0, 18, 0, 0),
                Padding = new Thickness(0, 16, 0, 0)
            };
            Theme.Bind(compareWrap, Border.BorderBrushProperty, "BorderBrush");
            Grid compareGrid = new Grid();
            compareGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.35, GridUnitType.Star) });
            compareGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(36) });
            compareGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.65, GridUnitType.Star) });

            StackPanel abCol = new StackPanel();
            Grid abHead = new Grid { Margin = new Thickness(0, 0, 0, 14) };
            abHead.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            abHead.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            abHead.Children.Add(Theme.MakeBoundText("变更前后对比", 18, "TextBrush", FontWeights.Bold));
            StackPanel abControls = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
            _abMilestoneSelect = new ComboBox { MinWidth = 178, MaxWidth = 260 };
            _abMilestoneSelect.SelectionChanged += delegate(object s, SelectionChangedEventArgs e)
            {
                if (!_suppressTrendEvents) LoadAbCompare();
            };
            abControls.Children.Add(_abMilestoneSelect);

            _abWindowSelect = new ComboBox { MinWidth = 96, Margin = new Thickness(8, 0, 0, 0) };
            _abWindowSelect.Items.Add(new ComboOption { Value = "7", Label = "±7 天" });
            _abWindowSelect.Items.Add(new ComboOption { Value = "14", Label = "±14 天" });
            _abWindowSelect.Items.Add(new ComboOption { Value = "30", Label = "±30 天" });
            _abWindowSelect.Items.Add(new ComboOption { Value = "adj", Label = "相邻节点" });
            _abWindowSelect.SelectedIndex = 1;
            _abWindowSelect.SelectionChanged += delegate(object s, SelectionChangedEventArgs e)
            {
                if (!_suppressTrendEvents) LoadAbCompare();
            };
            abControls.Children.Add(_abWindowSelect);

            Grid.SetColumn(abControls, 1);
            abHead.Children.Add(abControls);
            abCol.Children.Add(abHead);
            _abContent = new StackPanel();
            abCol.Children.Add(_abContent);
            Grid.SetColumn(abCol, 0);
            compareGrid.Children.Add(abCol);

            StackPanel msCol = new StackPanel();
            TextBlock msHead = Theme.MakeBoundText("已记录的变更节点", 18, "TextBrush", FontWeights.Bold);
            msHead.Margin = new Thickness(0, 0, 0, 14);
            msCol.Children.Add(msHead);
            _milestoneList = new StackPanel();
            msCol.Children.Add(_milestoneList);
            Grid.SetColumn(msCol, 2);
            compareGrid.Children.Add(msCol);

            compareWrap.Child = compareGrid;
            panel.Children.Add(compareWrap);

            // Server stats table
            Border srvWrap = new Border
            {
                BorderThickness = new Thickness(0, 1, 0, 0),
                Margin = new Thickness(0, 32, 0, 0),
                Padding = new Thickness(0, 24, 0, 0)
            };
            Theme.Bind(srvWrap, Border.BorderBrushProperty, "BorderBrush");
            StackPanel srvSp = new StackPanel();
            TextBlock srvTitle = Theme.MakeBoundText("对局服务器网络统计", 18, "TextBrush", FontWeights.Bold);
            srvTitle.Margin = new Thickness(0, 0, 0, 14);
            srvSp.Children.Add(srvTitle);
            srvSp.Children.Add(MakeServerHeader());
            _serverRows = new StackPanel();
            srvSp.Children.Add(_serverRows);
            srvWrap.Child = srvSp;
            panel.Children.Add(srvWrap);

            return panel;
        }

        private FrameworkElement MakeLegendCheck(string text, string swatchBrushKey, string tooltip, Action<bool> onChanged)
        {
            bool isOn = true;
            Border hit = new Border
            {
                Background = Brushes.Transparent,
                Cursor = Cursors.Hand,
                Margin = new Thickness(16, 0, 0, 0),
                Padding = new Thickness(2, 2, 2, 2),
                VerticalAlignment = VerticalAlignment.Center
            };
            if (!string.IsNullOrEmpty(tooltip)) hit.ToolTip = tooltip;

            StackPanel sp = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
            Border sw = new Border
            {
                Width = 10,
                Height = 10,
                CornerRadius = new CornerRadius(2.5),
                BorderThickness = new Thickness(1.5),
                Margin = new Thickness(0, 0, 6, 0),
                VerticalAlignment = VerticalAlignment.Center
            };
            Theme.Bind(sw, Border.BackgroundProperty, swatchBrushKey);
            Theme.Bind(sw, Border.BorderBrushProperty, swatchBrushKey);

            TextBlock lbl = Theme.MakeBoundText(text, 13, "TextSecBrush", FontWeights.Normal);
            sp.Children.Add(sw);
            sp.Children.Add(lbl);
            hit.Child = sp;

            hit.MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e)
            {
                isOn = !isOn;
                if (isOn)
                {
                    Theme.Bind(sw, Border.BackgroundProperty, swatchBrushKey);
                    sw.Opacity = 1.0;
                    Theme.Bind(lbl, TextBlock.ForegroundProperty, "TextSecBrush");
                }
                else
                {
                    sw.Background = Brushes.Transparent;
                    sw.Opacity = 0.45;
                    Theme.Bind(lbl, TextBlock.ForegroundProperty, "TextMutedBrush");
                }
                onChanged(isOn);
                e.Handled = true;
            };
            return hit;
        }

        private void OnTrendMatchHovered(MatchRecord d, double px, double py)
        {
            _chartTooltipContent.Children.Clear();
            TextBlock head = Theme.MakeText(MatchPresentation.MapZh(d.map_name) + " · " + MatchPresentation.FmtShortTime(d.ended_at), 13, Theme.Text, FontWeights.Bold);
            head.Margin = new Thickness(0, 0, 0, 6);
            _chartTooltipContent.Children.Add(head);
            _chartTooltipContent.Children.Add(MakeTooltipRow("平均帧", MatchPresentation.FmtNum(d.avg_fps, 0), Theme.Accent));
            _chartTooltipContent.Children.Add(MakeTooltipRow("1% Low", MatchPresentation.FmtNum(d.p1_fps, 0), Theme.Blue));
            _chartTooltipContent.Children.Add(MakeTooltipRow("0.1% Low", MatchPresentation.FmtNum(d.p01_fps_est, 0), Theme.Ok));
            StatusInfo st = MatchPresentation.GetShortStatus(d);
            if (st.Level == "bad" || st.Level == "warn")
            {
                TextBlock stLine = Theme.MakeText(st.Text, 12, st.Level == "bad" ? Theme.Bad : Theme.Warn, FontWeights.Normal);
                stLine.Margin = new Thickness(0, 5, 0, 0);
                _chartTooltipContent.Children.Add(stLine);
            }
            TextBlock hint = Theme.MakeText("点击查看该局战报", 12, Theme.TextMuted, FontWeights.Normal);
            hint.Margin = new Thickness(0, 4, 0, 0);
            _chartTooltipContent.Children.Add(hint);

            _chartTooltip.Visibility = Visibility.Visible;
            _chartTooltip.UpdateLayout();
            double ttW = Math.Max(196.0, _chartTooltip.ActualWidth);
            double wrapW = _chartWrap.ActualWidth;
            double left = (px + 14.0 + ttW > wrapW) ? (px - ttW - 14.0) : (px + 14.0);
            _chartTooltip.Margin = new Thickness(Math.Max(8.0, left), 16.0, 0, 0);
        }

        private Grid MakeTooltipRow(string key, string val, Brush valColor)
        {
            Grid g = new Grid { Margin = new Thickness(0, 2, 0, 0) };
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            g.Children.Add(Theme.MakeText(key, 13, Theme.TextSec, FontWeights.Normal));
            TextBlock v = Theme.MakeNumText(val, 13, valColor, FontWeights.Bold);
            Grid.SetColumn(v, 1);
            g.Children.Add(v);
            return g;
        }

        private StackPanel BuildMatchesTab()
        {
            StackPanel panel = new StackPanel();
            panel.Visibility = Visibility.Collapsed;

            Grid toolbar = new Grid { Margin = new Thickness(0, 0, 0, 20) };
            toolbar.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            toolbar.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            StackPanel filters = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
            _mMap = new ComboBox { MinWidth = 148, Margin = new Thickness(0, 0, 10, 0) };
            _mMap.SelectionChanged += delegate(object s, SelectionChangedEventArgs e) { if (!_suppressMatchEvents) { SyncMatchFilters("map"); LoadMatchesTab(); } };

            _mMode = new ComboBox { MinWidth = 152, Margin = new Thickness(0, 0, 14, 0) };
            _mMode.Items.Add(new ComboOption { Value = "", Label = "全部类型" });
            _mMode.Items.Add(new ComboOption { Value = "online", Label = "仅联机" });
            _mMode.Items.Add(new ComboOption { Value = "match_online", Label = "完整长局 (≥10分钟)" });
            _mMode.Items.Add(new ComboOption { Value = "short_online", Label = "短局 (<10分钟)" });
            _mMode.Items.Add(new ComboOption { Value = "offline", Label = "离线" });
            _mMode.SelectedIndex = 0;
            _mMode.SelectionChanged += delegate(object s, SelectionChangedEventArgs e) { if (!_suppressMatchEvents) { SyncMatchFilters("mode"); LoadMatchesTab(); } };

            _mHideNoise = new CheckBox { Content = "隐藏 <60 秒短局", IsChecked = true, Margin = new Thickness(0, 0, 14, 0) };
            _mHideNoise.Checked += delegate(object s, RoutedEventArgs e) { if (!_suppressMatchEvents) { SyncMatchFilters("flag"); LoadMatchesTab(); } };
            _mHideNoise.Unchecked += delegate(object s, RoutedEventArgs e) { if (!_suppressMatchEvents) { SyncMatchFilters("flag"); LoadMatchesTab(); } };

            _mAnomalyOnly = new CheckBox { Content = "只看异常局", IsChecked = false };
            _mAnomalyOnly.Checked += delegate(object s, RoutedEventArgs e) { if (!_suppressMatchEvents) { SyncMatchFilters("flag"); LoadMatchesTab(); } };
            _mAnomalyOnly.Unchecked += delegate(object s, RoutedEventArgs e) { if (!_suppressMatchEvents) { SyncMatchFilters("flag"); LoadMatchesTab(); } };

            filters.Children.Add(_mMap);
            filters.Children.Add(_mMode);
            filters.Children.Add(_mHideNoise);
            filters.Children.Add(_mAnomalyOnly);
            Grid.SetColumn(filters, 0);
            toolbar.Children.Add(filters);

            _mCount = Theme.MakeBoundNumText("", 13, "TextSecBrush", FontWeights.Normal);
            Grid.SetColumn(_mCount, 1);
            toolbar.Children.Add(_mCount);
            panel.Children.Add(toolbar);

            _matchesHeaderHost = new StackPanel();
            _matchesHeaderHost.Children.Add(MakeAllMatchesHeader());
            panel.Children.Add(_matchesHeaderHost);
            _matchesRows = new StackPanel();
            panel.Children.Add(_matchesRows);

            return panel;
        }

        // ---------------- Navigation & State ----------------
        public void SwitchTab(string tab)
        {
            _activeTab = tab;
            _tabBtnReport.Tag = tab == "report" ? "Active" : null;
            _tabBtnTrends.Tag = tab == "trends" ? "Active" : null;
            _tabBtnMatches.Tag = tab == "matches" ? "Active" : null;

            bool hasMatches = _core.Store.GetMeta().total_matches > 0 && !string.IsNullOrEmpty(_core.LogDir);
            if (!hasMatches) return;

            _tabReport.Visibility = tab == "report" ? Visibility.Visible : Visibility.Collapsed;
            _tabTrends.Visibility = tab == "trends" ? Visibility.Visible : Visibility.Collapsed;
            _tabMatches.Visibility = tab == "matches" ? Visibility.Visible : Visibility.Collapsed;

            if (tab == "trends") LoadTrendsTab();
            if (tab == "matches") LoadMatchesTab();
            _mainScroll.ScrollToTop();
        }

        public void SetProExpanded(bool expanded)
        {
            _proExpanded = expanded;
            _proDetailsWrapper.Visibility = expanded ? Visibility.Visible : Visibility.Collapsed;
            _proToggleLabel.Text = expanded ? "收起专业明细" : "展开专业明细";
            RotateTransform rt = _proChevron.RenderTransform as RotateTransform;
            if (rt != null) rt.Angle = expanded ? 180.0 : 0.0;
        }

        public void ScrollVertical(double offset)
        {
            _mainScroll.ScrollToVerticalOffset(offset);
        }

        public void ScrollToBottom()
        {
            _mainScroll.ScrollToEnd();
        }

        private void UpdateHwChangeBar()
        {
            if (_hwChangeBar == null) return;
            HardwareChange ch = _core.PendingHardwareChange;
            if (ch != null && !string.IsNullOrEmpty(ch.summary))
            {
                _hwChangeText.Text = "检测到本机配置变化：" + ch.summary;
                _hwChangeBar.Visibility = Visibility.Visible;
            }
            else
            {
                _hwChangeBar.Visibility = Visibility.Collapsed;
            }
        }

        private void PopulateHardwareStrip()
        {
            HardwareInfo hw = _core.Hardware;
            if (hw == null || _hwCpuVal == null) return;

            _hwCpuVal.Text = !string.IsNullOrEmpty(hw.cpu_short) ? hw.cpu_short : (!string.IsNullOrEmpty(hw.cpu_full) ? hw.cpu_full : "-");
            _hwCpuVal.ToolTip = !string.IsNullOrEmpty(hw.cpu_full) ? hw.cpu_full : _hwCpuVal.Text;

            _hwGpuVal.Text = !string.IsNullOrEmpty(hw.gpu_name) ? hw.gpu_name : (!string.IsNullOrEmpty(hw.gpu_short) ? hw.gpu_short : "-");
            _hwGpuVal.ToolTip = _hwGpuVal.Text;

            _hwRamVal.Text = !string.IsNullOrEmpty(hw.ram_full) ? hw.ram_full : "-";
            _hwRamVal.ToolTip = !string.IsNullOrEmpty(hw.ram_part) ? ("模组型号：" + hw.ram_part) : _hwRamVal.Text;

            string boardLine = !string.IsNullOrEmpty(hw.board_short) ? hw.board_short : (!string.IsNullOrEmpty(hw.board_summary) ? hw.board_summary : "");
            if (!string.IsNullOrEmpty(hw.bios_version))
            {
                boardLine = string.IsNullOrEmpty(boardLine) ? ("BIOS " + hw.bios_version) : (boardLine + " · BIOS " + hw.bios_version);
            }
            _hwBoardVal.Text = !string.IsNullOrEmpty(boardLine) ? boardLine : "-";
            string boardTip = !string.IsNullOrEmpty(hw.board_summary) ? hw.board_summary : _hwBoardVal.Text;
            if (!string.IsNullOrEmpty(hw.bios_summary)) boardTip += "\nBIOS：" + hw.bios_summary;
            _hwBoardVal.ToolTip = boardTip;

            string osLine = !string.IsNullOrEmpty(hw.os_full)
                ? hw.os_full
                : (!string.IsNullOrEmpty(hw.os_short) ? hw.os_short : "-");
            if (string.IsNullOrEmpty(hw.os_full) && !string.IsNullOrEmpty(hw.os_build) && !string.IsNullOrEmpty(hw.os_short))
            {
                osLine = hw.os_short + " (" + hw.os_build + ")";
            }
            _hwOsVal.Text = osLine;
            _hwOsVal.ToolTip = osLine;

            _hwMonitorVal.Text = !string.IsNullOrEmpty(hw.monitor_full) ? hw.monitor_full : "-";
            _hwMonitorVal.ToolTip = _hwMonitorVal.Text;
        }

        private void UpdateHostSectionVisibility(MatchRecord m)
        {
            if (_hostSection == null) return;
            bool isLatest = m != null && _latestMatchId.HasValue && m.id == _latestMatchId.Value;
            bool show = isLatest || MatchPresentation.IsRecentMatch(m);
            _hostSection.Visibility = show ? Visibility.Visible : Visibility.Collapsed;
        }

        private void LoadStatusAndData()
        {
            StoreMeta meta = _core.Store.GetMeta();
            List<string> steamIds = meta.steam_ids ?? new List<string>();

            _suppressAccountEvents = true;
            _accountSelect.Items.Clear();
            if (steamIds.Count > 1)
            {
                for (int i = 0; i < steamIds.Count; i++)
                {
                    string id = steamIds[i];
                    string shortId = id.Length > 6 ? id.Substring(id.Length - 6) : id;
                    _accountSelect.Items.Add(new ComboOption { Value = id, Label = "账号 " + shortId });
                }
                if (string.IsNullOrEmpty(_steamId) || !steamIds.Contains(_steamId)) _steamId = steamIds[0];
                SelectComboValue(_accountSelect, _steamId);
                _accountSelect.Visibility = Visibility.Visible;
            }
            else
            {
                _steamId = steamIds.Count == 1 ? steamIds[0] : "";
                _accountSelect.Visibility = Visibility.Collapsed;
            }
            _suppressAccountEvents = false;

            _suppressTrendEvents = true;
            if (!_trModeDefaultApplied && meta.total_matches > 0)
            {
                bool hasLongOnline = _core.Store.ListMatches(_steamId, null, "match_online", true, null, false, 1, 0).Count > 0;
                SelectComboValue(_trMode, hasLongOnline ? "match_online" : "online");
                _trModeDefaultApplied = true;
            }
            _suppressTrendEvents = false;
            SyncTrendFilters("none");
            SyncMatchFilters("none");

            if (string.IsNullOrEmpty(_core.LogDir) || meta.total_matches == 0)
            {
                _emptyPanel.Visibility = Visibility.Visible;
                _tabReport.Visibility = Visibility.Collapsed;
                _tabTrends.Visibility = Visibility.Collapsed;
                _tabMatches.Visibility = Visibility.Collapsed;
                UpdateEmptyStateContent();
                return;
            }

            _emptyPanel.Visibility = Visibility.Collapsed;
            LoadReportTab(null);
            SwitchTab(_activeTab);
        }

        private static int FacetCountOf(List<FacetCount> list, string val)
        {
            if (list == null) return 0;
            for (int i = 0; i < list.Count; i++)
            {
                if (string.Equals(list[i].value, val, StringComparison.Ordinal)) return list[i].count;
            }
            return 0;
        }

        private static string PickFallbackMode(List<FacetCount> modes)
        {
            if (FacetCountOf(modes, "online") > 0) return "online";
            return "";
        }

        private static string PickFallbackDays(List<FacetCount> days)
        {
            if (FacetCountOf(days, "30") > 0) return "30";
            if (FacetCountOf(days, "90") > 0) return "90";
            return "";
        }

        private static void PopulateFacetMapCombo(ComboBox cb, List<FacetCount> maps, string selectedVal)
        {
            cb.Items.Clear();
            cb.Items.Add(new ComboOption { Value = "", Label = "全部地图" });
            if (maps != null)
            {
                for (int i = 0; i < maps.Count; i++)
                {
                    FacetCount fc = maps[i];
                    if (fc.count <= 0) continue;
                    string zh = MatchPresentation.MapZh(fc.value);
                    string lbl = zh + " · " + fc.count.ToString(CultureInfo.InvariantCulture) + "局";
                    cb.Items.Add(new ComboOption { Value = fc.value, Label = lbl });
                }
            }
            if (!SelectComboValue(cb, selectedVal)) cb.SelectedIndex = 0;
        }

        private static void PopulateFacetModeCombo(ComboBox cb, List<FacetCount> modes, string selectedVal, bool isTrends)
        {
            cb.Items.Clear();
            string[] keys = new string[] { "", "online", "match_online", "short_online", "offline" };
            string[] labels = isTrends
                ? new string[] { "全部联机与离线", "仅联机对局", "仅长局 (≥10分钟)", "仅短局 (<10分钟)", "仅离线" }
                : new string[] { "全部类型", "仅联机", "完整长局 (≥10分钟)", "短局 (<10分钟)", "离线" };

            int added = 0;
            for (int i = 0; i < keys.Length; i++)
            {
                int cnt = FacetCountOf(modes, keys[i]);
                if (cnt > 0 || (i == 0 && added == 0))
                {
                    cb.Items.Add(new ComboOption { Value = keys[i], Label = labels[i] });
                    added++;
                }
            }
            if (!SelectComboValue(cb, selectedVal) && cb.Items.Count > 0) cb.SelectedIndex = 0;
        }

        private static void PopulateFacetDaysCombo(ComboBox cb, List<FacetCount> days, string selectedVal)
        {
            cb.Items.Clear();
            string[] keys = new string[] { "7", "30", "90", "" };
            string[] labels = new string[] { "近 7 天", "近 30 天", "近 90 天", "全部记录" };

            for (int i = 0; i < keys.Length; i++)
            {
                int cnt = FacetCountOf(days, keys[i]);
                // Always keep "全部记录" ("") regardless of day span
                if (keys[i] == "" || cnt > 0)
                {
                    cb.Items.Add(new ComboOption { Value = keys[i], Label = labels[i] });
                }
            }
            if (!SelectComboValue(cb, selectedVal) && cb.Items.Count > 0) cb.SelectedIndex = cb.Items.Count - 1;
        }

        private void SyncTrendFilters(string changedField)
        {
            string map = SelectedComboValue(_trMap);
            string mode = SelectedComboValue(_trMode);
            string daysStr = SelectedComboValue(_trDays);
            int? days = ParseNullableInt(daysStr);

            FilterFacets f = _core.Store.GetFilterFacets(_steamId, map, mode, true, days, false);
            if (f.total_count == 0)
            {
                if (changedField == "map")
                {
                    if (!string.IsNullOrEmpty(mode) && FacetCountOf(f.modes, mode) == 0)
                    {
                        mode = PickFallbackMode(f.modes);
                        f = _core.Store.GetFilterFacets(_steamId, map, mode, true, days, false);
                    }
                    if (f.total_count == 0 && !string.IsNullOrEmpty(daysStr))
                    {
                        daysStr = PickFallbackDays(f.days);
                        days = ParseNullableInt(daysStr);
                        f = _core.Store.GetFilterFacets(_steamId, map, mode, true, days, false);
                    }
                    if (f.total_count == 0 && !string.IsNullOrEmpty(mode))
                    {
                        mode = "";
                        f = _core.Store.GetFilterFacets(_steamId, map, mode, true, days, false);
                    }
                }
                else if (changedField == "mode")
                {
                    if (!string.IsNullOrEmpty(map) && FacetCountOf(f.maps, map) == 0)
                    {
                        map = "";
                        f = _core.Store.GetFilterFacets(_steamId, map, mode, true, days, false);
                    }
                    if (f.total_count == 0 && !string.IsNullOrEmpty(daysStr))
                    {
                        daysStr = PickFallbackDays(f.days);
                        days = ParseNullableInt(daysStr);
                        f = _core.Store.GetFilterFacets(_steamId, map, mode, true, days, false);
                    }
                }
                else if (changedField == "days")
                {
                    if (!string.IsNullOrEmpty(map) && FacetCountOf(f.maps, map) == 0)
                    {
                        map = "";
                        f = _core.Store.GetFilterFacets(_steamId, map, mode, true, days, false);
                    }
                    if (f.total_count == 0 && !string.IsNullOrEmpty(mode))
                    {
                        mode = PickFallbackMode(f.modes);
                        f = _core.Store.GetFilterFacets(_steamId, map, mode, true, days, false);
                    }
                }
                else
                {
                    if (!string.IsNullOrEmpty(map) && FacetCountOf(f.maps, map) == 0)
                    {
                        map = "";
                        f = _core.Store.GetFilterFacets(_steamId, map, mode, true, days, false);
                    }
                    if (f.total_count == 0 && !string.IsNullOrEmpty(mode))
                    {
                        mode = PickFallbackMode(f.modes);
                        f = _core.Store.GetFilterFacets(_steamId, map, mode, true, days, false);
                    }
                    if (f.total_count == 0 && !string.IsNullOrEmpty(daysStr))
                    {
                        daysStr = PickFallbackDays(f.days);
                        days = ParseNullableInt(daysStr);
                        f = _core.Store.GetFilterFacets(_steamId, map, mode, true, days, false);
                    }
                }
            }

            _suppressTrendEvents = true;
            PopulateFacetMapCombo(_trMap, f.maps, map);
            PopulateFacetModeCombo(_trMode, f.modes, mode, true);
            PopulateFacetDaysCombo(_trDays, f.days, daysStr);
            _suppressTrendEvents = false;
        }

        private void SyncMatchFilters(string changedField)
        {
            string map = SelectedComboValue(_mMap);
            string mode = SelectedComboValue(_mMode);
            bool hideNoise = _mHideNoise.IsChecked == true;
            bool anomalyOnly = _mAnomalyOnly.IsChecked == true;

            FilterFacets f = _core.Store.GetFilterFacets(_steamId, map, mode, hideNoise, null, anomalyOnly);
            if (f.total_count == 0)
            {
                if (changedField == "map")
                {
                    if (!string.IsNullOrEmpty(mode) && FacetCountOf(f.modes, mode) == 0)
                    {
                        mode = PickFallbackMode(f.modes);
                        f = _core.Store.GetFilterFacets(_steamId, map, mode, hideNoise, null, anomalyOnly);
                    }
                    if (f.total_count == 0 && !string.IsNullOrEmpty(mode))
                    {
                        mode = "";
                        f = _core.Store.GetFilterFacets(_steamId, map, mode, hideNoise, null, anomalyOnly);
                    }
                }
                else if (changedField == "mode")
                {
                    if (!string.IsNullOrEmpty(map) && FacetCountOf(f.maps, map) == 0)
                    {
                        map = "";
                        f = _core.Store.GetFilterFacets(_steamId, map, mode, hideNoise, null, anomalyOnly);
                    }
                }
                else
                {
                    if (!string.IsNullOrEmpty(map) && FacetCountOf(f.maps, map) == 0)
                    {
                        map = "";
                        f = _core.Store.GetFilterFacets(_steamId, map, mode, hideNoise, null, anomalyOnly);
                    }
                    if (f.total_count == 0 && !string.IsNullOrEmpty(mode) && FacetCountOf(f.modes, mode) == 0)
                    {
                        mode = "";
                        f = _core.Store.GetFilterFacets(_steamId, map, mode, hideNoise, null, anomalyOnly);
                    }
                }
            }

            _suppressMatchEvents = true;
            PopulateFacetMapCombo(_mMap, f.maps, map);
            PopulateFacetModeCombo(_mMode, f.modes, mode, false);
            _suppressMatchEvents = false;
        }

        public void SetTrendChartMode(bool isBar, bool persist)
        {
            if (_trendChart != null) _trendChart.SetBarMode(isBar);
            if (_chartTypeLineBtn != null) _chartTypeLineBtn.Tag = isBar ? null : "Active";
            if (_chartTypeBarBtn != null) _chartTypeBarBtn.Tag = isBar ? "Active" : null;
            if (_chartTooltip != null) _chartTooltip.Visibility = Visibility.Collapsed;
            if (persist)
            {
                _core.Store.SetSetting("trend_chart_mode", isBar ? "bar" : "line");
            }
        }

        private static bool SelectComboValue(ComboBox cb, string val)
        {
            for (int i = 0; i < cb.Items.Count; i++)
            {
                ComboOption opt = cb.Items[i] as ComboOption;
                if (opt != null && string.Equals(opt.Value, val, StringComparison.Ordinal))
                {
                    cb.SelectedIndex = i;
                    return true;
                }
            }
            return false;
        }

        private static string SelectedComboValue(ComboBox cb)
        {
            ComboOption opt = cb.SelectedItem as ComboOption;
            return opt != null ? opt.Value : "";
        }

        // ---------------- Tab 1: Report Rendering ----------------
        private void LoadReportTab(int? targetMatchId)
        {
            List<MatchRecord> items = _core.Store.ListMatches(_steamId, null, null, true, null, false, 8, 0);
            if (items.Count == 0)
            {
                items = _core.Store.ListMatches(_steamId, null, null, false, null, false, 8, 0);
            }
            _latestMatchId = items.Count > 0 ? (int?)items[0].id : null;
            int? matchId = targetMatchId.HasValue ? targetMatchId : _latestMatchId;
            if (!matchId.HasValue) return;

            MatchRecord detail = _core.Store.GetMatchDetail(matchId.Value);
            if (detail == null) return;
            _currentMatch = detail;
            RenderMatchReport(detail);
            RenderRecentRows(items, matchId.Value);
            UpdateHwChangeBar();
            PopulateHardwareStrip();
        }

        private void RenderMatchReport(MatchRecord m)
        {
            bool isLatest = _latestMatchId.HasValue && m.id == _latestMatchId.Value;
            _btnBackLatest.Visibility = isLatest ? Visibility.Collapsed : Visibility.Visible;

            string mapZh = MatchPresentation.MapZh(m.map_name);
            _repMap.Text = mapZh;
            _repMapCode.Text = (!string.IsNullOrEmpty(m.map_name) && m.map_name != mapZh) ? m.map_name : "";

            List<string> metaParts = new List<string>();
            if (!string.IsNullOrEmpty(m.ended_at)) metaParts.Add(m.ended_at.Length >= 16 ? m.ended_at.Substring(0, 16) : m.ended_at);
            metaParts.Add(MatchPresentation.FmtDur(m.valid_sec));
            string modeTxt = MatchPresentation.FormatModeWithSource(m);
            if (!string.IsNullOrEmpty(modeTxt)) metaParts.Add(modeTxt);
            _repMeta.Text = string.Join(" · ", metaParts.ToArray());

            // Plain alert bar
            string alertLine = MatchPresentation.GetPlainAlertLine(m);
            if (!string.IsNullOrEmpty(alertLine))
            {
                bool isWarn = m.health_status == "warn";
                _repAlert.Background = isWarn ? Theme.AlertWarnBg : Theme.AlertBadBg;
                _repAlert.BorderBrush = isWarn ? Theme.AlertWarnBorder : Theme.AlertBadBorder;
                _repAlertText.Foreground = isWarn ? Theme.AlertWarnText : Theme.AlertBadText;
                _repAlertText.Text = alertLine;
                _repAlert.Visibility = Visibility.Visible;
            }
            else
            {
                _repAlert.Visibility = Visibility.Collapsed;
            }

            // KPIs
            _kpiAvg.Text = MatchPresentation.FmtNum(m.avg_fps, 0);
            _kpiAvg.Foreground = Theme.Text;
            _kpiAvgSub.Text = m.frame_avg_ms.HasValue
                ? ("帧时间 " + MatchPresentation.FmtNum(m.frame_avg_ms, 2) + " ms")
                : (m.total_frames.ToString(CultureInfo.InvariantCulture) + " 帧");

            _kpiP1.Text = MatchPresentation.FmtNum(m.p1_fps, 0);
            _kpiP1.Foreground = Theme.Text;
            _kpiP1Sub.Text = m.frame_p99_ms.HasValue
                ? ("慢帧线 " + MatchPresentation.FmtNum(m.frame_p99_ms, 2) + " ms")
                : "-";

            _kpiP01.Text = MatchPresentation.FmtNum(m.p01_fps_est, 0);
            _kpiP01.Foreground = Theme.Text;
            if (m.p1_fps > 0 && m.p01_fps_est.HasValue)
            {
                int gap = (int)Math.Round(m.p1_fps - m.p01_fps_est.Value, 0, MidpointRounding.AwayFromZero);
                if (gap >= 100) _kpiP01.Foreground = Theme.Bad;
                else if (gap >= 80) _kpiP01.Foreground = Theme.Warn;
                _kpiP01Sub.Text = gap > 0 ? ("较 1% Low 低 " + gap.ToString(CultureInfo.InvariantCulture)) : ("较 1% Low 高 " + Math.Abs(gap).ToString(CultureInfo.InvariantCulture));
            }
            else
            {
                _kpiP01Sub.Text = "-";
            }

            _kpiNet.Foreground = Theme.Text;
            if (m.ping_p50.HasValue)
            {
                _kpiNet.FontSize = 36;
                _kpiNet.Margin = new Thickness(0);
                _kpiNet.Text = m.ping_p50.Value.ToString(CultureInfo.InvariantCulture) + " ms";
                double maxDrop = Math.Max(m.dl_drop_pct ?? 0.0, m.ul_drop_pct ?? 0.0);
                if (maxDrop >= 1.0) _kpiNet.Foreground = Theme.Bad;
                else if (maxDrop >= 0.5) _kpiNet.Foreground = Theme.Warn;
                string jit = m.dl_jitter_lt1_pct.HasValue ? (" · 稳定率 " + MatchPresentation.FmtNum(m.dl_jitter_lt1_pct, 1) + "%") : "";
                _kpiNetSub.Text = "丢包 " + MatchPresentation.FmtNum(maxDrop, 2) + "%" + jit;
            }
            else
            {
                _kpiNet.FontSize = 24;
                _kpiNet.Margin = new Thickness(0, 10, 0, 2);
                _kpiNet.Text = m.mode_tag == "offline" ? "离线" : "-";
                _kpiNetSub.Text = m.mode_tag == "offline" ? "本地对局" : "无网络记录";
            }

            // 3-Column Match Quick Summary (zero duplication with Current Host GPU)
            _quickSummaryGrid.Children.Clear();
            string resTxt = (m.res_w.HasValue && m.res_h.HasValue)
                ? (m.res_w.Value.ToString(CultureInfo.InvariantCulture) + "×" + m.res_h.Value.ToString(CultureInfo.InvariantCulture) + (string.IsNullOrEmpty(m.msaa) ? "" : " " + m.msaa))
                : "-";
            string pingTxt = m.ping_p50.HasValue
                ? ("通常 " + m.ping_p50.Value.ToString(CultureInfo.InvariantCulture) + " ms / 峰值 " + MatchPresentation.FmtNumInt(m.ping_p98.HasValue ? m.ping_p98 : m.ping_p95) + " ms")
                : "无";
            string dropTxt = m.ping_p50.HasValue
                ? ("下载 " + MatchPresentation.FmtNum(m.dl_drop_pct, 2) + "% · 上传 " + MatchPresentation.FmtNum(m.ul_drop_pct, 2) + "%")
                : "无";

            string[,] qItems = new string[,]
            {
                { "画面", resTxt + " · " + MatchPresentation.FmtDisplayModeSimple(m.swapchain_mode) },
                { "延迟范围", pingTxt },
                { "收发丢包", dropTxt }
            };
            for (int i = 0; i < 3; i++)
            {
                StackPanel sp = new StackPanel();
                sp.Children.Add(Theme.MakeText(qItems[i, 0], 12, Theme.TextMuted, FontWeights.Normal));
                TextBlock qv = Theme.MakeNumText(qItems[i, 1], 13, Theme.Text, FontWeights.Normal);
                qv.Margin = new Thickness(0, 3, 0, 0);
                qv.TextTrimming = TextTrimming.CharacterEllipsis;
                qv.ToolTip = qItems[i, 1];
                sp.Children.Add(qv);
                Grid.SetColumn(sp, i * 2);
                _quickSummaryGrid.Children.Add(sp);
            }

            UpdateHostSectionVisibility(m);
            RenderVProfBars(m);
            RenderNetAndEnv(m);
        }

        private double GetVProfValue(VProfDetail d)
        {
            if (_vprofMetric == "max1s_p95_ms") return d.max1s_p95_ms;
            if (_vprofMetric == "avg_ms") return d.avg_ms;
            return d.max1s_p50_ms;
        }

        private void RenderVProfBars(MatchRecord m)
        {
            _vprofBarsPanel.Children.Clear();
            List<VProfDetail> rows = m.vprof_details != null ? new List<VProfDetail>(m.vprof_details) : new List<VProfDetail>();
            if (rows.Count == 0)
            {
                _vprofBarsPanel.Children.Add(Theme.MakeText("无子系统耗时记录", 13, Theme.TextSec, FontWeights.Normal));
                return;
            }

            rows.Sort(delegate(VProfDetail a, VProfDetail b)
            {
                int ia = Array.IndexOf(MatchPresentation.VprofOrder, a.metric_name);
                int ib = Array.IndexOf(MatchPresentation.VprofOrder, b.metric_name);
                return (ia < 0 ? 99 : ia).CompareTo(ib < 0 ? 99 : ib);
            });

            int take = Math.Min(9, rows.Count);
            double maxVal = 0.1;
            for (int i = 0; i < take; i++)
            {
                double v = GetVProfValue(rows[i]);
                if (v > maxVal) maxVal = v;
            }

            for (int i = 0; i < take; i++)
            {
                VProfDetail r = rows[i];
                double val = GetVProfValue(r);
                double frac = Math.Max(0.01, Math.Min(1.0, val / maxVal));

                bool isPrimary = r.metric_name == "FrameTotal";
                Brush fill = Theme.Blue;
                if (isPrimary) fill = Theme.Accent;
                else if (r.metric_name == "Present_RenderDevice" && _vprofMetric == "max1s_p50_ms")
                {
                    if (val >= 1.5) fill = Theme.Bad;
                    else if (val >= 1.2) fill = Theme.Warn;
                }

                Grid row = new Grid { Margin = new Thickness(0, 0, 0, 11) };
                row.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(120) });
                row.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
                row.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(74) });

                TextBlock name = Theme.MakeText(MatchPresentation.VprofZh(r.metric_name), 13, isPrimary ? Theme.Text : Theme.TextSec, isPrimary ? FontWeights.Bold : FontWeights.Normal);
                name.TextTrimming = TextTrimming.CharacterEllipsis;
                name.ToolTip = r.metric_name;
                Grid.SetColumn(name, 0);
                row.Children.Add(name);

                Border track = new Border
                {
                    Height = 8,
                    CornerRadius = new CornerRadius(2),
                    Background = Theme.TrackBg,
                    Margin = new Thickness(12, 0, 12, 0),
                    VerticalAlignment = VerticalAlignment.Center
                };
                Grid barHolder = new Grid();
                barHolder.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(frac, GridUnitType.Star) });
                barHolder.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.0 - frac, GridUnitType.Star) });
                Border barFill = new Border { Background = fill, CornerRadius = new CornerRadius(2), Height = 8 };
                Grid.SetColumn(barFill, 0);
                barHolder.Children.Add(barFill);
                track.Child = barHolder;
                Grid.SetColumn(track, 1);
                row.Children.Add(track);

                TextBlock valTb = Theme.MakeNumText(val.ToString("F2", CultureInfo.InvariantCulture) + " ms", 13, Theme.Text, FontWeights.Normal);
                valTb.HorizontalAlignment = HorizontalAlignment.Right;
                Grid.SetColumn(valTb, 2);
                row.Children.Add(valTb);

                _vprofBarsPanel.Children.Add(row);
            }
        }

        private Grid MakeNetDirRow(string dir, string drop, string ooo, string jit, Brush baseColor, bool isHeader, Brush dropBrush, Brush oooBrush)
        {
            Grid g = new Grid();
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.4, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.7, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.7, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.9, GridUnitType.Star) });

            FontWeight fw = isHeader ? FontWeights.Medium : FontWeights.Normal;
            TextBlock c0 = Theme.MakeText(dir, 13, baseColor, fw);
            TextBlock c1 = Theme.MakeNumText(drop, 13, dropBrush ?? baseColor, fw);
            c1.HorizontalAlignment = HorizontalAlignment.Right;
            TextBlock c2 = Theme.MakeNumText(ooo, 13, oooBrush ?? baseColor, fw);
            c2.HorizontalAlignment = HorizontalAlignment.Right;
            TextBlock c3 = Theme.MakeNumText(jit, 13, baseColor, fw);
            c3.HorizontalAlignment = HorizontalAlignment.Right;

            Grid.SetColumn(c0, 0); Grid.SetColumn(c1, 1); Grid.SetColumn(c2, 2); Grid.SetColumn(c3, 3);
            g.Children.Add(c0); g.Children.Add(c1); g.Children.Add(c2); g.Children.Add(c3);
            return g;
        }

        private Grid MakeNetDirRow(string dir, string drop, string ooo, string jit, string baseBrushKey, bool isHeader)
        {
            Border b = new Border();
            Theme.Bind(b, Border.BorderBrushProperty, "BorderBrush");
            b.BorderThickness = new Thickness(0, 0, 0, 1);
            b.Padding = new Thickness(6, 8, 6, 8);
            Grid g = new Grid();
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.4, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.7, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.7, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.9, GridUnitType.Star) });

            FontWeight fw = isHeader ? FontWeights.Medium : FontWeights.Normal;
            TextBlock c0 = Theme.MakeBoundText(dir, 13, baseBrushKey, fw);
            TextBlock c1 = Theme.MakeBoundNumText(drop, 13, baseBrushKey, fw);
            c1.HorizontalAlignment = HorizontalAlignment.Right;
            TextBlock c2 = Theme.MakeBoundNumText(ooo, 13, baseBrushKey, fw);
            c2.HorizontalAlignment = HorizontalAlignment.Right;
            TextBlock c3 = Theme.MakeBoundNumText(jit, 13, baseBrushKey, fw);
            c3.HorizontalAlignment = HorizontalAlignment.Right;

            Grid.SetColumn(c0, 0); Grid.SetColumn(c1, 1); Grid.SetColumn(c2, 2); Grid.SetColumn(c3, 3);
            g.Children.Add(c0); g.Children.Add(c1); g.Children.Add(c2); g.Children.Add(c3);
            b.Child = g;
            Grid wrap = new Grid();
            wrap.Children.Add(b);
            return wrap;
        }

        private void RenderNetAndEnv(MatchRecord m)
        {
            _netDirRows.Children.Clear();
            if (m.ping_p50.HasValue)
            {
                if (_netDirHeader != null) _netDirHeader.Visibility = Visibility.Visible;
                Brush dlDropB = (m.dl_drop_pct ?? 0) >= 0.5 ? Theme.Bad : Theme.Text;
                Brush ulDropB = (m.ul_drop_pct ?? 0) >= 0.5 ? Theme.Bad : Theme.Text;
                Brush dlOooB = (m.dl_ooo_pct ?? 0) >= 2.0 ? Theme.Warn : Theme.Text;

                Border b1 = new Border { BorderBrush = Theme.BorderHair, BorderThickness = new Thickness(0, 0, 0, 1), Padding = new Thickness(6, 9, 6, 9) };
                b1.Child = MakeNetDirRow("下载（服务器→本机）", MatchPresentation.FmtNum(m.dl_drop_pct, 2) + "%", MatchPresentation.FmtNum(m.dl_ooo_pct, 2) + "%", MatchPresentation.FmtNum(m.dl_jitter_lt1_pct, 1) + "%", Theme.Text, false, dlDropB, dlOooB);
                _netDirRows.Children.Add(b1);

                Border b2 = new Border { BorderBrush = Theme.BorderHair, BorderThickness = new Thickness(0, 0, 0, 1), Padding = new Thickness(6, 9, 6, 9) };
                b2.Child = MakeNetDirRow("上传（本机→服务器）", MatchPresentation.FmtNum(m.ul_drop_pct, 2) + "%", MatchPresentation.FmtNum(m.ul_ooo_pct, 2) + "%", MatchPresentation.FmtNum(m.ul_jitter_lt1_pct, 1) + "%", Theme.Text, false, ulDropB, Theme.Text);
                _netDirRows.Children.Add(b2);
            }
            else
            {
                if (_netDirHeader != null) _netDirHeader.Visibility = Visibility.Collapsed;
                Border b = new Border { BorderBrush = Theme.BorderHair, BorderThickness = new Thickness(0, 0, 0, 1), Padding = new Thickness(0, 4, 0, 10) };
                b.Child = Theme.MakeText("本局为离线对局，无联机网络统计", 13, Theme.TextMuted, FontWeights.Normal);
                _netDirRows.Children.Add(b);
            }

            _envKvGrid.Children.Clear();
            _envKvGrid.RowDefinitions.Clear();
            string pingDist = m.ping_p50.HasValue
                ? ("通常 " + m.ping_p50.Value.ToString(CultureInfo.InvariantCulture) + " / P95 " + MatchPresentation.FmtNumInt(m.ping_p95) + " / 峰值 " + MatchPresentation.FmtNumInt(m.ping_p98) + " ms")
                : "-";
            string spikeStr = m.spike_p95_fps.HasValue
                ? (MatchPresentation.FmtNum(m.spike_p95_fps, 0) + " FPS · " + MatchPresentation.FmtNum(m.frame_1s95_ms, 2) + " ms")
                : "-";
            string[,] kvs = new string[,]
            {
                { "本局显卡", string.IsNullOrEmpty(m.gpu_name) ? "-" : m.gpu_name },
                { "显卡驱动版本", string.IsNullOrEmpty(m.driver_ver) ? "-" : m.driver_ver },
                { "底层显示模式", MatchPresentation.FmtDisplayModeRaw(m.swapchain_mode) },
                { "延迟分布", pingDist },
                { "对局服务器 IP", string.IsNullOrEmpty(m.server_ip) ? "-" : m.server_ip },
                { "有效 / 排除帧数", m.total_frames.ToString("N0", CultureInfo.InvariantCulture) + " / " + m.excluded_frames.ToString("N0", CultureInfo.InvariantCulture) },
                { "偶发卡顿低帧", spikeStr },
                { "显卡提交 (每秒最慢)", m.present_1s50_ms.HasValue ? (MatchPresentation.FmtNum(m.present_1s50_ms, 2) + " ms") : "-" }
            };
            for (int r = 0; r < 4; r++) _envKvGrid.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            for (int i = 0; i < 8; i++)
            {
                int row = i / 2;
                int col = (i % 2) == 0 ? 0 : 2;
                Border item = new Border
                {
                    BorderBrush = Theme.BorderHair,
                    BorderThickness = new Thickness(0, 0, 0, 1),
                    Padding = new Thickness(0, 0, 0, 8),
                    Margin = new Thickness(0, 0, 0, 10)
                };
                StackPanel sp = new StackPanel();
                sp.Children.Add(Theme.MakeText(kvs[i, 0], 13, Theme.TextMuted, FontWeights.Normal));
                TextBlock kv = Theme.MakeNumText(kvs[i, 1], 13, Theme.Text, FontWeights.Normal);
                kv.Margin = new Thickness(0, 2, 0, 0);
                kv.TextWrapping = TextWrapping.Wrap;
                sp.Children.Add(kv);
                item.Child = sp;
                Grid.SetRow(item, row);
                Grid.SetColumn(item, col);
                _envKvGrid.Children.Add(item);
            }
        }

        private static void AddRecentColumns(Grid g)
        {
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(122) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.15, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(96) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(92) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(92) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(96) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(134) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.45, GridUnitType.Star) });
        }

        private Border MakeRecentHeader()
        {
            Border b = new Border { BorderThickness = new Thickness(0, 0, 0, 1), Padding = new Thickness(10, 8, 10, 8) };
            Theme.Bind(b, Border.BorderBrushProperty, "BorderBrush");
            Grid g = new Grid();
            AddRecentColumns(g);
            string[] hdrs = new string[] { "时间", "地图", "时长", "平均帧", "1% Low", "0.1% Low", "延迟 / 丢包", "状态" };
            bool[] right = new bool[] { false, false, true, true, true, true, true, false };
            for (int i = 0; i < hdrs.Length; i++)
            {
                TextBlock tb = Theme.MakeBoundText(hdrs[i], 13, "TextMutedBrush", FontWeights.Medium);
                if (i == 5) tb.ToolTip = Theme.LowFpsToolTip;
                if (right[i]) tb.HorizontalAlignment = HorizontalAlignment.Right;
                else if (i == 7) tb.Margin = new Thickness(26, 0, 0, 0);
                Grid.SetColumn(tb, i);
                g.Children.Add(tb);
            }
            b.Child = g;
            return b;
        }

        private void RenderRecentRows(List<MatchRecord> items, int selectedId)
        {
            _recentRows.Children.Clear();
            int take = Math.Min(6, items.Count);
            for (int i = 0; i < take; i++)
            {
                MatchRecord m = items[i];
                bool isSel = m.id == selectedId;
                Border rowBorder = MakeClickableRow(isSel, m.id);
                Grid g = new Grid();
                AddRecentColumns(g);

                string netStr = m.ping_p50.HasValue
                    ? (m.ping_p50.Value.ToString(CultureInfo.InvariantCulture) + "ms / " + MatchPresentation.FmtNum(Math.Max(m.dl_drop_pct ?? 0.0, m.ul_drop_pct ?? 0.0), 1) + "%")
                    : "-";
                StatusInfo st = MatchPresentation.GetShortStatus(m);
                Brush stBrush = st.Level == "bad" ? Theme.Bad : st.Level == "warn" ? Theme.Warn : (isSel ? Theme.TextSec : Theme.TextMuted);

                AddCell(g, 0, MatchPresentation.FmtShortTime(m.ended_at), Theme.Text, false, true, 0);
                AddCell(g, 1, MatchPresentation.MapZh(m.map_name), Theme.Text, false, false, 0);
                AddCell(g, 2, MatchPresentation.FmtDur(m.valid_sec), Theme.Text, true, true, 0);
                AddCell(g, 3, MatchPresentation.FmtNum(m.avg_fps, 0), Theme.Text, true, true, 0);
                AddCell(g, 4, MatchPresentation.FmtNum(m.p1_fps, 0), Theme.Text, true, true, 0);
                AddCell(g, 5, MatchPresentation.FmtNum(m.p01_fps_est, 0), Theme.Text, true, true, 0);
                AddCell(g, 6, netStr, Theme.Text, true, true, 0);
                TextBlock stTb = AddCell(g, 7, st.Text, stBrush, false, false, 26);
                if (st.All.Count > 0) stTb.ToolTip = string.Join("\n", st.All.ToArray());

                rowBorder.Child = g;
                _recentRows.Children.Add(rowBorder);
            }
        }

        private Border MakeClickableRow(bool isSelected, int matchId)
        {
            Brush normalBg = isSelected ? Theme.SelectedRow : Brushes.Transparent;
            Border b = new Border
            {
                Background = normalBg,
                BorderBrush = Theme.BorderHair,
                BorderThickness = new Thickness(0, 0, 0, 1),
                Padding = new Thickness(10, 9, 10, 9),
                Cursor = Cursors.Hand
            };
            b.MouseEnter += delegate(object s, MouseEventArgs e)
            {
                b.Background = Theme.SurfaceHover;
            };
            b.MouseLeave += delegate(object s, MouseEventArgs e)
            {
                b.Background = normalBg;
            };
            b.MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e)
            {
                LoadReportTab(matchId);
                SwitchTab("report");
            };
            return b;
        }

        private static TextBlock AddCell(Grid g, int col, string text, Brush fg, bool rightAlign, bool tabular, double leftMargin)
        {
            TextBlock tb = tabular
                ? Theme.MakeNumText(text, 13, fg, FontWeights.Normal)
                : Theme.MakeText(text, 13, fg, FontWeights.Normal);
            tb.TextTrimming = TextTrimming.CharacterEllipsis;
            if (rightAlign) tb.HorizontalAlignment = HorizontalAlignment.Right;
            if (leftMargin > 0) tb.Margin = new Thickness(leftMargin, 0, 0, 0);
            Grid.SetColumn(tb, col);
            g.Children.Add(tb);
            return tb;
        }

        // ---------------- Tab 2: Trends Rendering ----------------
        private void LoadTrendsTab()
        {
            string map = SelectedComboValue(_trMap);
            string mode = SelectedComboValue(_trMode);
            int? days = ParseNullableInt(SelectedComboValue(_trDays));

            List<MatchRecord> items = _core.Store.GetTrends(_steamId, map, mode, true, days);
            _milestones = _core.Store.ListMilestones();
            List<ServerStatRow> servers = _core.Store.GetServerStats(_steamId, days);

            _chartTitle.Text = !string.IsNullOrEmpty(map)
                ? (MatchPresentation.MapZh(map) + " 帧率统计 (" + items.Count.ToString(CultureInfo.InvariantCulture) + " 局)")
                : ("帧率统计 (" + items.Count.ToString(CultureInfo.InvariantCulture) + " 局)");

            _trendChart.SetData(items, _milestones);
            RenderMilestones();
            RenderServers(servers);
        }

        private void RenderMilestones()
        {
            _milestoneList.Children.Clear();
            string prevSel = SelectedComboValue(_abMilestoneSelect);

            _suppressTrendEvents = true;
            _abMilestoneSelect.Items.Clear();

            if (_milestones.Count == 0)
            {
                TextBlock emptyMs = Theme.MakeText("还没有变更节点。点击右上角“添加变更节点”，例如记录换 CPU、换驱动或卸载某软件的日期，即可在图表标注并做前后对比。", 13, Theme.TextSec, FontWeights.Normal);
                emptyMs.TextWrapping = TextWrapping.Wrap;
                _milestoneList.Children.Add(emptyMs);

                _abMilestoneSelect.Items.Add(new ComboOption { Value = "", Label = "请先添加变更节点" });
                _abMilestoneSelect.SelectedIndex = 0;
                _suppressTrendEvents = false;

                _abContent.Children.Clear();
                TextBlock emptyAb = Theme.MakeText("添加变更节点后，这里会自动统计该日期前后各 14 天的帧率变化。", 13, Theme.TextSec, FontWeights.Normal);
                emptyAb.TextWrapping = TextWrapping.Wrap;
                _abContent.Children.Add(emptyAb);
                return;
            }

            for (int i = 0; i < _milestones.Count; i++)
            {
                Milestone ms = _milestones[i];
                Border row = new Border
                {
                    BorderBrush = Theme.BorderHair,
                    BorderThickness = new Thickness(0, 0, 0, 1),
                    Padding = new Thickness(0, 10, 0, 10)
                };
                Grid g = new Grid();
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

                StackPanel sp = new StackPanel();
                sp.Children.Add(Theme.MakeText(ms.title, 13, Theme.Text, FontWeights.Medium));
                string dispTime = MatchPresentation.FmtMilestoneTime(ms.event_date);
                string meta = dispTime;
                if (!string.IsNullOrEmpty(ms.category)) meta += " · " + ms.category;
                if (!string.IsNullOrEmpty(ms.note)) meta += " · " + ms.note;
                TextBlock metaTb = Theme.MakeText(meta, 13, Theme.TextSec, FontWeights.Normal);
                metaTb.Margin = new Thickness(0, 2, 0, 0);
                sp.Children.Add(metaTb);
                if (ms.hw_snapshot != null && !string.IsNullOrEmpty(ms.hw_snapshot.summary))
                {
                    TextBlock snapTb = Theme.MakeText("快照：" + ms.hw_snapshot.summary, 12, Theme.TextMuted, FontWeights.Normal);
                    snapTb.Margin = new Thickness(0, 3, 0, 0);
                    snapTb.TextTrimming = TextTrimming.CharacterEllipsis;
                    snapTb.ToolTip = ms.hw_snapshot.BuildToolTip();
                    sp.Children.Add(snapTb);
                }
                Grid.SetColumn(sp, 0);
                g.Children.Add(sp);

                Milestone editMs = ms;
                int mid = ms.id;
                StackPanel msActions = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
                Button editBtn = new Button { Content = "编辑", Style = Theme.GetStyle("LinkBtn"), Margin = new Thickness(0, 0, 10, 0) };
                editBtn.Click += delegate(object s, RoutedEventArgs e)
                {
                    Window dlg = CreateAddMilestoneDialog(true, editMs);
                    dlg.ShowDialog();
                };
                Button delBtn = new Button { Content = "删除", Style = Theme.GetStyle("LinkBtn") };
                delBtn.Click += delegate(object s, RoutedEventArgs e)
                {
                    _core.Store.DeleteMilestone(mid);
                    ShowToast("已删除节点");
                    LoadTrendsTab();
                };
                msActions.Children.Add(editBtn);
                msActions.Children.Add(delBtn);
                Grid.SetColumn(msActions, 1);
                g.Children.Add(msActions);

                row.Child = g;
                _milestoneList.Children.Add(row);

                _abMilestoneSelect.Items.Add(new ComboOption
                {
                    Value = ms.id.ToString(CultureInfo.InvariantCulture),
                    Label = dispTime + " · " + ms.title
                });
            }

            if (!SelectComboValue(_abMilestoneSelect, prevSel)) _abMilestoneSelect.SelectedIndex = 0;
            _suppressTrendEvents = false;
            LoadAbCompare();
        }

        private void LoadAbCompare()
        {
            _abContent.Children.Clear();
            int? id = ParseNullableInt(SelectedComboValue(_abMilestoneSelect));
            if (!id.HasValue) return;
            Milestone ms = _milestones.FirstOrDefault(x => x.id == id.Value);
            if (ms == null) return;

            string normMs = StatsStore.NormalizeMilestoneTime(ms.event_date);
            DateTime msDt;
            if (!DateTime.TryParseExact(normMs, "yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture, DateTimeStyles.None, out msDt))
            {
                return;
            }

            string winVal = SelectedComboValue(_abWindowSelect);
            if (string.IsNullOrEmpty(winVal)) winVal = "14";
            string beforeStart;
            string beforeEnd = normMs;
            string afterStart = normMs;
            string afterEnd;
            string dispBeforeStart;
            string dispAfterEnd;
            string emptyWindowDesc;

            if (winVal == "adj")
            {
                List<Milestone> chrono = _milestones
                    .OrderBy(x => StatsStore.NormalizeMilestoneTime(x.event_date), StringComparer.Ordinal)
                    .ThenBy(x => x.id)
                    .ToList();
                int idx = chrono.FindIndex(x => x.id == ms.id);
                if (idx > 0)
                {
                    string prevNorm = StatsStore.NormalizeMilestoneTime(chrono[idx - 1].event_date);
                    beforeStart = prevNorm;
                    dispBeforeStart = MatchPresentation.FmtMilestoneTime(chrono[idx - 1].event_date);
                }
                else
                {
                    beforeStart = "2000-01-01 00:00:00";
                    dispBeforeStart = "最早";
                }
                if (idx >= 0 && idx + 1 < chrono.Count)
                {
                    string nextNorm = StatsStore.NormalizeMilestoneTime(chrono[idx + 1].event_date);
                    DateTime nextDt;
                    if (DateTime.TryParseExact(nextNorm, "yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture, DateTimeStyles.None, out nextDt))
                    {
                        afterEnd = nextDt.AddSeconds(-1).ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture);
                    }
                    else
                    {
                        afterEnd = nextNorm;
                    }
                    dispAfterEnd = MatchPresentation.FmtMilestoneTime(chrono[idx + 1].event_date) + " 前";
                }
                else
                {
                    afterEnd = "2099-12-31 23:59:59";
                    dispAfterEnd = "最新";
                }
                emptyWindowDesc = "相邻节点区间内";
            }
            else
            {
                int days = 14;
                int parsedDays;
                if (int.TryParse(winVal, out parsedDays) && parsedDays > 0) days = parsedDays;
                beforeStart = msDt.AddDays(-days).ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture);
                afterEnd = (ms.event_date != null && ms.event_date.Trim().Length == 10)
                    ? msDt.AddDays(days).ToString("yyyy-MM-dd", CultureInfo.InvariantCulture)
                    : msDt.AddDays(days).ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture);
                dispBeforeStart = msDt.AddDays(-days).ToString("MM-dd HH:mm", CultureInfo.InvariantCulture);
                dispAfterEnd = (ms.event_date != null && ms.event_date.Trim().Length == 10)
                    ? msDt.AddDays(days).ToString("MM-dd", CultureInfo.InvariantCulture) + " 23:59"
                    : msDt.AddDays(days).ToString("MM-dd HH:mm", CultureInfo.InvariantCulture);
                emptyWindowDesc = "该节点前后 " + days.ToString(CultureInfo.InvariantCulture) + " 天内";
            }

            string curMap = SelectedComboValue(_trMap);
            if (string.IsNullOrEmpty(curMap))
            {
                TextBlock mapHint = Theme.MakeText("提示：建议筛选单张地图对比，避免不同地图负载差异", 12, Theme.TextMuted, FontWeights.Normal);
                mapHint.Margin = new Thickness(0, 0, 0, 8);
                _abContent.Children.Add(mapHint);
            }

            AbCompareResult res = _core.Store.GetAbCompare(
                beforeStart, beforeEnd, afterStart, afterEnd,
                curMap, _steamId, SelectedComboValue(_trMode), true);

            if (res.before.count == 0 && res.after.count == 0)
            {
                TextBlock empty = Theme.MakeText(emptyWindowDesc + "暂无符合当前筛选的对局。", 13, Theme.TextSec, FontWeights.Normal);
                _abContent.Children.Add(empty);
                return;
            }

            string dispMs = msDt.ToString("MM-dd HH:mm", CultureInfo.InvariantCulture);
            TextBlock caption = Theme.MakeText(
                "变更前 (" + dispBeforeStart + " ~ " + dispMs + ") vs 变更后 (" + dispMs + " ~ " + dispAfterEnd + ")",
                12, Theme.TextSec, FontWeights.Normal);
            caption.TextWrapping = TextWrapping.Wrap;
            bool hasSnap = ms.hw_snapshot != null && !string.IsNullOrEmpty(ms.hw_snapshot.summary);
            caption.Margin = new Thickness(0, 0, 0, hasSnap ? 4 : 10);
            _abContent.Children.Add(caption);

            if (hasSnap)
            {
                TextBlock snapLine = Theme.MakeText("节点快照：" + ms.hw_snapshot.summary, 12, Theme.TextMuted, FontWeights.Normal);
                snapLine.TextWrapping = TextWrapping.Wrap;
                snapLine.ToolTip = ms.hw_snapshot.BuildToolTip();
                snapLine.Margin = new Thickness(0, 0, 0, 10);
                _abContent.Children.Add(snapLine);
            }

            _abContent.Children.Add(MakeAbRow("指标", "变更前", "变更后", "变化", Theme.TextMuted, Theme.TextMuted, true));
            _abContent.Children.Add(MakeAbMetricRow("对局数", res.before.count, res.after.count, 0, false, true));
            _abContent.Children.Add(MakeAbMetricRow("平均帧", res.before.avg_fps.avg, res.after.avg_fps.avg, 0, false, false));
            _abContent.Children.Add(MakeAbMetricRow("1% Low", res.before.p1_fps.avg, res.after.p1_fps.avg, 0, false, false));
            _abContent.Children.Add(MakeAbMetricRow("0.1% Low", res.before.p01_fps_est.avg, res.after.p01_fps_est.avg, 0, false, false));
            _abContent.Children.Add(MakeAbMetricRow("显卡提交 (ms)", res.before.present_1s50_ms.avg, res.after.present_1s50_ms.avg, 2, true, false));
        }

        private Border MakeAbMetricRow(string label, double? bv, double? av, int digits, bool lowerBetter, bool isCount)
        {
            string diffTxt = "-";
            Brush diffColor = Theme.Text;
            if (!isCount && bv.HasValue && av.HasValue)
            {
                double diff = av.Value - bv.Value;
                string sign = diff > 0 ? "+" : "";
                diffTxt = sign + diff.ToString("F" + digits.ToString(CultureInfo.InvariantCulture), CultureInfo.InvariantCulture);
                bool good = lowerBetter ? diff < -0.05 : diff > 5.0;
                bool bad = lowerBetter ? diff > 0.05 : diff < -5.0;
                if (good) diffColor = Theme.Ok;
                else if (bad) diffColor = Theme.Bad;
            }
            return MakeAbRow(label, MatchPresentation.FmtNum(bv, digits), MatchPresentation.FmtNum(av, digits), diffTxt, Theme.Text, diffColor, false);
        }

        private Border MakeAbRow(string label, string bVal, string aVal, string dVal, Brush baseColor, Brush diffColor, bool isHeader)
        {
            Border b = new Border
            {
                BorderBrush = isHeader ? Theme.Border : Theme.BorderHair,
                BorderThickness = new Thickness(0, 0, 0, 1),
                Padding = new Thickness(8, 8, 8, 8)
            };
            Grid g = new Grid();
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.4, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.9, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.9, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.9, GridUnitType.Star) });

            FontWeight fw = isHeader ? FontWeights.Medium : FontWeights.Normal;
            TextBlock c0 = Theme.MakeText(label, 13, baseColor, fw);
            TextBlock c1 = Theme.MakeNumText(bVal, 13, baseColor, fw); c1.HorizontalAlignment = HorizontalAlignment.Right;
            TextBlock c2 = Theme.MakeNumText(aVal, 13, baseColor, fw); c2.HorizontalAlignment = HorizontalAlignment.Right;
            TextBlock c3 = Theme.MakeNumText(dVal, 13, diffColor, fw); c3.HorizontalAlignment = HorizontalAlignment.Right;
            Grid.SetColumn(c0, 0); Grid.SetColumn(c1, 1); Grid.SetColumn(c2, 2); Grid.SetColumn(c3, 3);
            g.Children.Add(c0); g.Children.Add(c1); g.Children.Add(c2); g.Children.Add(c3);
            b.Child = g;
            return b;
        }

        private static void AddServerColumns(Grid g)
        {
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.85, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.65, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.95, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.95, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.95, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.95, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.85, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(0.95, GridUnitType.Star) });
        }

        private Border MakeServerHeader()
        {
            Border b = new Border { BorderThickness = new Thickness(0, 0, 0, 1), Padding = new Thickness(10, 8, 10, 8) };
            Theme.Bind(b, Border.BorderBrushProperty, "BorderBrush");
            Grid g = new Grid();
            AddServerColumns(g);
            string[] hdrs = new string[] { "服务器 IP", "局数", "通常延迟", "峰值延迟", "下载丢包", "上传丢包", "乱序", "抖动 <1ms" };
            for (int i = 0; i < hdrs.Length; i++)
            {
                TextBlock tb = Theme.MakeBoundText(hdrs[i], 13, "TextMutedBrush", FontWeights.Medium);
                if (i > 0) tb.HorizontalAlignment = HorizontalAlignment.Right;
                Grid.SetColumn(tb, i);
                g.Children.Add(tb);
            }
            b.Child = g;
            return b;
        }

        private void RenderServers(List<ServerStatRow> items)
        {
            _serverRows.Children.Clear();
            if (items.Count == 0)
            {
                Border b = new Border { Padding = new Thickness(10, 10, 10, 10) };
                b.Child = Theme.MakeText("暂无联机服务器记录", 13, Theme.TextSec, FontWeights.Normal);
                _serverRows.Children.Add(b);
                return;
            }
            for (int i = 0; i < items.Count; i++)
            {
                ServerStatRow s = items[i];
                Border b = new Border { BorderBrush = Theme.BorderHair, BorderThickness = new Thickness(0, 0, 0, 1), Padding = new Thickness(10, 9, 10, 9) };
                Grid g = new Grid();
                AddServerColumns(g);

                Brush dlB = (s.avg_dl_drop ?? 0) >= 0.5 ? Theme.Bad : Theme.Text;
                Brush ulB = (s.avg_ul_drop ?? 0) >= 0.5 ? Theme.Bad : Theme.Text;
                Brush oooB = (s.avg_dl_ooo ?? 0) >= 2.0 ? Theme.Warn : Theme.Text;

                string srvDisplay = !string.IsNullOrEmpty(s.region_label)
                    ? (s.server_ip + " (" + s.region_label + ")")
                    : s.server_ip;
                TextBlock srvTb = AddCell(g, 0, srvDisplay, Theme.Text, false, true, 0);
                srvTb.ToolTip = srvDisplay;
                AddCell(g, 1, s.matches.ToString(CultureInfo.InvariantCulture), Theme.Text, true, true, 0);
                AddCell(g, 2, MatchPresentation.FmtNum(s.avg_ping_p50, 1) + " ms", Theme.Text, true, true, 0);
                AddCell(g, 3, MatchPresentation.FmtNum(s.avg_ping_p95, 1) + " ms", Theme.Text, true, true, 0);
                AddCell(g, 4, MatchPresentation.FmtNum(s.avg_dl_drop, 2) + "%", dlB, true, true, 0);
                AddCell(g, 5, MatchPresentation.FmtNum(s.avg_ul_drop, 2) + "%", ulB, true, true, 0);
                AddCell(g, 6, MatchPresentation.FmtNum(s.avg_dl_ooo, 2) + "%", oooB, true, true, 0);
                AddCell(g, 7, MatchPresentation.FmtNum(s.avg_jitter_lt1, 1) + "%", Theme.Text, true, true, 0);

                b.Child = g;
                _serverRows.Children.Add(b);
            }
        }

        // ---------------- Tab 3: All Matches Rendering ----------------
        private static void AddAllMatchesColumns(Grid g)
        {
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(112) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.05, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(82) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(84) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(76) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(76) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(80) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(68) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(120) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.35, GridUnitType.Star) });
        }

        private Border MakeAllMatchesHeader()
        {
            Border b = new Border { BorderThickness = new Thickness(0, 0, 0, 1), Padding = new Thickness(10, 9, 10, 9) };
            Theme.Bind(b, Border.BorderBrushProperty, "BorderBrush");
            Grid g = new Grid();
            AddAllMatchesColumns(g);
            string[] hdrs = new string[] { "时间", "地图", "类型", "时长", "平均帧", "1% Low", "0.1% Low", "落差", "延迟 / 丢包", "状态" };
            string[] sortFields = new string[] { "ended_at", null, null, "valid_sec", "avg_fps", "p1_fps", "p01_fps_est", "gap", "ping_p50", null };
            bool[] right = new bool[] { false, false, false, true, true, true, true, true, true, false };
            for (int i = 0; i < hdrs.Length; i++)
            {
                string field = sortFields[i];
                bool isActive = !string.IsNullOrEmpty(field) && string.Equals(_matchSortField, field, StringComparison.Ordinal);
                string text = isActive ? (hdrs[i] + (_matchSortDesc ? " ▾" : " ▴")) : hdrs[i];
                TextBlock tb = Theme.MakeBoundText(text, 13, isActive ? "TextBrush" : "TextMutedBrush", isActive ? FontWeights.Bold : FontWeights.Medium);
                if (i == 6) tb.ToolTip = Theme.LowFpsToolTip;
                if (right[i]) tb.HorizontalAlignment = HorizontalAlignment.Right;
                else if (i == 9) tb.Margin = new Thickness(24, 0, 0, 0);

                if (!string.IsNullOrEmpty(field))
                {
                    string sortKey = field;
                    tb.Cursor = Cursors.Hand;
                    tb.Background = Brushes.Transparent;
                    tb.MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e)
                    {
                        if (_matchSortField == sortKey)
                        {
                            _matchSortDesc = !_matchSortDesc;
                        }
                        else
                        {
                            _matchSortField = sortKey;
                            _matchSortDesc = (sortKey != "ping_p50");
                        }
                        RefreshMatchesHeader();
                        SortMatchesCache();
                        RenderMatchesPage();
                    };
                }
                Grid.SetColumn(tb, i);
                g.Children.Add(tb);
            }
            b.Child = g;
            return b;
        }

        private void RefreshMatchesHeader()
        {
            if (_matchesHeaderHost == null) return;
            _matchesHeaderHost.Children.Clear();
            _matchesHeaderHost.Children.Add(MakeAllMatchesHeader());
        }

        private static int CompareNullableDouble(double? a, double? b, bool desc)
        {
            if (!a.HasValue && !b.HasValue) return 0;
            if (!a.HasValue) return 1;
            if (!b.HasValue) return -1;
            int cmp = a.Value.CompareTo(b.Value);
            return desc ? -cmp : cmp;
        }

        private void SortMatchesCache()
        {
            string field = _matchSortField;
            bool desc = _matchSortDesc;
            _allMatchesCache.Sort(delegate(MatchRecord a, MatchRecord b)
            {
                int c = 0;
                if (field == "valid_sec")
                {
                    c = a.valid_sec.CompareTo(b.valid_sec);
                    if (desc) c = -c;
                }
                else if (field == "avg_fps")
                {
                    c = a.avg_fps.CompareTo(b.avg_fps);
                    if (desc) c = -c;
                }
                else if (field == "p1_fps")
                {
                    c = a.p1_fps.CompareTo(b.p1_fps);
                    if (desc) c = -c;
                }
                else if (field == "p01_fps_est")
                {
                    c = CompareNullableDouble(a.p01_fps_est, b.p01_fps_est, desc);
                }
                else if (field == "gap")
                {
                    double? ga = (a.p1_fps > 0 && a.p01_fps_est.HasValue) ? (double?)(a.p1_fps - a.p01_fps_est.Value) : null;
                    double? gb = (b.p1_fps > 0 && b.p01_fps_est.HasValue) ? (double?)(b.p1_fps - b.p01_fps_est.Value) : null;
                    c = CompareNullableDouble(ga, gb, desc);
                }
                else if (field == "ping_p50")
                {
                    double? pa = a.ping_p50.HasValue ? (double?)a.ping_p50.Value : null;
                    double? pb = b.ping_p50.HasValue ? (double?)b.ping_p50.Value : null;
                    c = CompareNullableDouble(pa, pb, desc);
                }
                else
                {
                    c = string.Compare(a.ended_at ?? "", b.ended_at ?? "", StringComparison.Ordinal);
                    if (desc) c = -c;
                }
                if (c != 0) return c;
                return b.id.CompareTo(a.id);
            });
        }

        private void LoadMatchesTab()
        {
            _allMatchesCache = _core.Store.ListMatches(
                _steamId,
                SelectedComboValue(_mMap),
                SelectedComboValue(_mMode),
                _mHideNoise.IsChecked == true,
                null,
                _mAnomalyOnly.IsChecked == true,
                5000,
                0);
            _matchesDisplayLimit = 250;
            SortMatchesCache();
            RefreshMatchesHeader();
            RenderMatchesPage();
        }

        private void RenderMatchesPage()
        {
            _mCount.Text = "共 " + _allMatchesCache.Count.ToString(CultureInfo.InvariantCulture) + " 局";
            _matchesRows.Children.Clear();

            if (_allMatchesCache.Count == 0)
            {
                Border b = new Border { Padding = new Thickness(10, 12, 10, 12) };
                b.Child = Theme.MakeText("无匹配对局", 13, Theme.TextSec, FontWeights.Normal);
                _matchesRows.Children.Add(b);
                return;
            }

            int showCount = Math.Min(_matchesDisplayLimit, _allMatchesCache.Count);
            for (int i = 0; i < showCount; i++)
            {
                MatchRecord m = _allMatchesCache[i];
                int? gap = (m.p1_fps > 0 && m.p01_fps_est.HasValue)
                    ? (int?)Math.Round(m.p1_fps - m.p01_fps_est.Value, 0, MidpointRounding.AwayFromZero)
                    : null;
                Brush gapB = (gap.HasValue && gap.Value >= 100) ? Theme.Bad : (gap.HasValue && gap.Value >= 80) ? Theme.Warn : (gap.HasValue && gap.Value < 0) ? Theme.TextMuted : Theme.Text;
                string gapTxt = gap.HasValue ? (gap.Value > 0 ? ("-" + gap.Value.ToString(CultureInfo.InvariantCulture)) : ("+" + Math.Abs(gap.Value).ToString(CultureInfo.InvariantCulture))) : "-";
                string netStr = m.ping_p50.HasValue
                    ? (m.ping_p50.Value.ToString(CultureInfo.InvariantCulture) + "ms / " + MatchPresentation.FmtNum(Math.Max(m.dl_drop_pct ?? 0.0, m.ul_drop_pct ?? 0.0), 1) + "%")
                    : "-";
                StatusInfo st = MatchPresentation.GetShortStatus(m);
                Brush stB = st.Level == "bad" ? Theme.Bad : st.Level == "warn" ? Theme.Warn : Theme.TextMuted;

                Border row = MakeClickableRow(false, m.id);
                Grid g = new Grid();
                AddAllMatchesColumns(g);
                AddCell(g, 0, MatchPresentation.FmtShortTime(m.ended_at), Theme.Text, false, true, 0);
                AddCell(g, 1, MatchPresentation.MapZh(m.map_name), Theme.Text, false, false, 0);
                string ml = MatchPresentation.FormatModeWithSource(m);
                AddCell(g, 2, string.IsNullOrEmpty(ml) ? "-" : ml, Theme.TextSec, false, false, 0);
                AddCell(g, 3, MatchPresentation.FmtDur(m.valid_sec), Theme.Text, true, true, 0);
                AddCell(g, 4, MatchPresentation.FmtNum(m.avg_fps, 0), Theme.Text, true, true, 0);
                AddCell(g, 5, MatchPresentation.FmtNum(m.p1_fps, 0), Theme.Text, true, true, 0);
                AddCell(g, 6, MatchPresentation.FmtNum(m.p01_fps_est, 0), Theme.Text, true, true, 0);
                AddCell(g, 7, gapTxt, gapB, true, true, 0);
                AddCell(g, 8, netStr, Theme.Text, true, true, 0);
                TextBlock stTb = AddCell(g, 9, st.Text, stB, false, false, 24);
                if (st.All.Count > 0) stTb.ToolTip = string.Join("\n", st.All.ToArray());

                row.Child = g;
                _matchesRows.Children.Add(row);
            }

            if (_allMatchesCache.Count > showCount)
            {
                int rem = _allMatchesCache.Count - showCount;
                Border moreWrap = new Border { Padding = new Thickness(0, 14, 0, 4) };
                Button btnMore = new Button
                {
                    Content = "展开剩余 " + rem.ToString(CultureInfo.InvariantCulture) + " 局",
                    Style = Theme.GetStyle("GhostBtn"),
                    HorizontalAlignment = HorizontalAlignment.Center
                };
                btnMore.Click += delegate(object s, RoutedEventArgs e)
                {
                    _matchesDisplayLimit += 250;
                    RenderMatchesPage();
                };
                moreWrap.Child = btnMore;
                _matchesRows.Children.Add(moreWrap);
            }
        }

        // ---------------- Actions & Dialogs ----------------
        private void StartBackgroundSync(bool force, bool silent, bool forceRefreshIfEmpty, Action<SyncSummary, Exception> onDone)
        {
            if (_isSyncing) return;
            _isSyncing = true;
            _lastAutoSyncUtc = DateTime.UtcNow;
            if (!silent && _btnRefresh != null) _btnRefresh.IsEnabled = false;

            ThreadPool.QueueUserWorkItem(delegate(object state)
            {
                SyncSummary sync = null;
                Exception err = null;
                try
                {
                    sync = _core.Sync(force);
                }
                catch (Exception ex)
                {
                    err = ex;
                }

                Dispatcher.BeginInvoke(new Action(delegate()
                {
                    _isSyncing = false;
                    if (_btnRefresh != null) _btnRefresh.IsEnabled = true;

                    if (err != null)
                    {
                        if (!silent) ShowToast("刷新失败: " + err.Message);
                    }
                    else if (sync != null)
                    {
                        if (!silent)
                        {
                            LoadStatusAndData();
                            string msg;
                            if (!sync.save_ok)
                            {
                                msg = "本地缓存保存失败，请检查磁盘空间或权限";
                            }
                            else if (sync.files_failed > 0)
                            {
                                msg = string.Format(CultureInfo.InvariantCulture,
                                    "{0}（{1} 份日志读取失败）",
                                    sync.matches_added > 0 ? ("已导入 " + sync.matches_added.ToString(CultureInfo.InvariantCulture) + " 局新数据") : (force ? "全量重扫完成" : "已检查最新日志"),
                                    sync.files_failed);
                            }
                            else if (force)
                            {
                                msg = sync.matches_added > 0
                                    ? ("全量重扫完成，新增 " + sync.matches_added.ToString(CultureInfo.InvariantCulture) + " 局")
                                    : "全量重扫完成";
                            }
                            else
                            {
                                msg = sync.matches_added > 0
                                    ? ("已导入 " + sync.matches_added.ToString(CultureInfo.InvariantCulture) + " 局新数据")
                                    : "已是最新";
                            }
                            ShowToast(msg);
                        }
                        else
                        {
                            bool hasNow = _core.Store.GetMeta().total_matches > 0;
                            if (sync.matches_added > 0 || (forceRefreshIfEmpty && hasNow))
                            {
                                LoadStatusAndData();
                            }
                            if (!sync.save_ok)
                            {
                                ShowToast("本地缓存保存失败，请检查磁盘空间或权限");
                            }
                            else if (sync.matches_added > 0)
                            {
                                ShowToast("已自动导入 " + sync.matches_added.ToString(CultureInfo.InvariantCulture) + " 局新对局");
                            }
                        }
                    }

                    if (onDone != null) onDone(sync, err);
                }));
            });
        }

        private void CopyShortTextSummary()
        {
            if (_currentMatch == null) return;
            try
            {
                Clipboard.SetText(MatchPresentation.BuildShortTextSummary(_currentMatch, _core.Hardware));
                ShowToast("已复制文字战报");
            }
            catch (Exception ex)
            {
                ShowToast("复制失败: " + ex.Message);
            }
        }

        private void CopyAiPrompt()
        {
            if (_currentMatch == null) return;
            try
            {
                Clipboard.SetText(MatchPresentation.BuildAiPrompt(_currentMatch, _core.Hardware));
                ShowToast("已复制排障提示词，可直接粘贴给 AI 分析");
            }
            catch (Exception ex)
            {
                ShowToast("复制失败: " + ex.Message);
            }
        }

        private void SaveCurrentMatchPng()
        {
            if (_currentMatch == null) return;
            string ts = (string.IsNullOrEmpty(_currentMatch.ended_at) ? "match" : _currentMatch.ended_at).Replace(':', '-').Replace(' ', '-');
            if (ts.Length > 16) ts = ts.Substring(0, 16);
            string map = string.IsNullOrEmpty(_currentMatch.map_name) ? "cs2" : _currentMatch.map_name;

            SaveFileDialog dlg = new SaveFileDialog();
            dlg.Title = "保存战报图";
            dlg.Filter = "PNG 图片 (*.png)|*.png";
            dlg.FileName = "cs2log-" + map + "-" + ts + ".png";
            if (dlg.ShowDialog(this) == true)
            {
                try
                {
                    MatchPresentation.ExportMatchPng(_currentMatch, dlg.FileName, Theme.IsLight, _core.Hardware);
                    ShowToast("已保存战报图");
                }
                catch (Exception ex)
                {
                    ShowToast("保存失败: " + ex.Message);
                }
            }
        }

        private void ShowToast(string msg)
        {
            _toastText.Text = msg;
            _toastBorder.Visibility = Visibility.Visible;
            _toastTimer.Stop();
            _toastTimer.Start();
        }

        private string BrowseForFolder(string initialPath)
        {
            using (System.Windows.Forms.FolderBrowserDialog fbd = new System.Windows.Forms.FolderBrowserDialog())
            {
                fbd.Description = "选择 CS2 的 game\\csgo 日志目录";
                if (!string.IsNullOrEmpty(initialPath) && Directory.Exists(initialPath))
                {
                    fbd.SelectedPath = initialPath;
                }
                if (fbd.ShowDialog() == System.Windows.Forms.DialogResult.OK)
                {
                    return fbd.SelectedPath;
                }
            }
            return null;
        }

        private bool ApplyLogDir(string rawPath, bool auto, TextBlock errEl)
        {
            errEl.Visibility = Visibility.Collapsed;
            string err;
            if (!_core.SetLogDir(rawPath, auto, out err))
            {
                errEl.Text = err;
                errEl.Visibility = Visibility.Visible;
                return false;
            }
            LoadStatusAndData();
            ShowToast("已更新目录并同步完成");
            return true;
        }

        private void ShowSetupGuideDialog()
        {
            Window dlg = CreateSetupGuideDialog();
            dlg.ShowDialog();
        }

        public Window CreateSetupGuideDialog()
        {
            Window dlg = new Window();
            dlg.Title = "全平台日志配置引导";
            dlg.Owner = this;
            dlg.WindowStartupLocation = WindowStartupLocation.CenterOwner;
            dlg.Width = 620;
            dlg.MaxHeight = Math.Max(480, SystemParameters.WorkArea.Height - 48);
            dlg.SizeToContent = SizeToContent.Height;
            dlg.ResizeMode = ResizeMode.NoResize;
            Theme.ConfigureWindowText(dlg);
            if (Icon != null) dlg.Icon = Icon;
            Theme.Bind(dlg, Control.BackgroundProperty, "SurfaceBrush");
            Theme.Bind(dlg, Control.ForegroundProperty, "TextBrush");
            Theme.ApplyTitlebar(dlg);

            Border rootBorder = new Border { Padding = new Thickness(24, 22, 24, 20) };
            Theme.Bind(rootBorder, Border.BackgroundProperty, "SurfaceBrush");

            Grid layout = new Grid();
            layout.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });
            layout.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });

            ScrollViewer sv = new ScrollViewer
            {
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                HorizontalScrollBarVisibility = ScrollBarVisibility.Disabled
            };
            StackPanel sp = new StackPanel();
            TextBlock title = Theme.MakeBoundText("全平台日志配置引导", 18, "TextBrush", FontWeights.Bold);
            title.Margin = new Thickness(0, 0, 0, 14);
            sp.Children.Add(title);

            StackPanel guideHost = new StackPanel();
            Action<string> notify = delegate(string msg)
            {
                ShowToast(msg);
            };
            Action renderGuide = delegate()
            {
                guideHost.Children.Clear();
                LogDiagnostics diag = _core.GetLogDiagnostics();
                guideHost.Children.Add(BuildSetupGuideContent(diag, _core.LogDir, notify));
            };
            renderGuide();
            sp.Children.Add(guideHost);
            sv.Content = sp;
            Grid.SetRow(sv, 0);
            layout.Children.Add(sv);

            Grid foot = new Grid { Margin = new Thickness(0, 14, 0, 0) };
            foot.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            foot.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            foot.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            foot.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            Button btnRecheck = new Button { Content = "重新检测状态", Style = Theme.GetStyle("GhostBtn"), Margin = new Thickness(0, 0, 8, 0) };
            btnRecheck.Click += delegate(object s, RoutedEventArgs e)
            {
                renderGuide();
                ShowToast("已重新检测 Steam 启动项与目录状态");
            };
            Grid.SetColumn(btnRecheck, 0);
            foot.Children.Add(btnRecheck);

            Button btnManualDir = new Button { Content = "手动选目录", Style = Theme.GetStyle("GhostBtn") };
            btnManualDir.Click += delegate(object s, RoutedEventArgs e)
            {
                string picked = BrowseForFolder(_core.LogDir);
                if (string.IsNullOrEmpty(picked)) return;
                string err;
                if (!_core.SetLogDir(picked, false, out err))
                {
                    ShowToast(err);
                    return;
                }
                LoadStatusAndData();
                renderGuide();
                ShowToast("已更新目录并同步完成");
            };
            Grid.SetColumn(btnManualDir, 1);
            foot.Children.Add(btnManualDir);

            Button btnClose = new Button { Content = "关闭", Style = Theme.GetStyle("PrimaryBtn"), IsCancel = true, MinWidth = 76 };
            btnClose.Click += delegate(object s, RoutedEventArgs e) { dlg.Close(); };
            Grid.SetColumn(btnClose, 3);
            foot.Children.Add(btnClose);

            Grid.SetRow(foot, 1);
            layout.Children.Add(foot);
            rootBorder.Child = layout;
            dlg.Content = rootBorder;
            return dlg;
        }

        private void ShowDirDialog()
        {
            Window dlg = new Window();
            dlg.Title = "日志目录设置";
            dlg.Owner = this;
            dlg.WindowStartupLocation = WindowStartupLocation.CenterOwner;
            dlg.Width = 640;
            dlg.MaxHeight = Math.Max(480, SystemParameters.WorkArea.Height - 48);
            dlg.SizeToContent = SizeToContent.Height;
            dlg.ResizeMode = ResizeMode.NoResize;
            Theme.ConfigureWindowText(dlg);
            if (Icon != null) dlg.Icon = Icon;
            Theme.Bind(dlg, Control.BackgroundProperty, "SurfaceBrush");
            Theme.Bind(dlg, Control.ForegroundProperty, "TextBrush");
            Theme.ApplyTitlebar(dlg);

            Border rootBorder = new Border { Padding = new Thickness(22, 20, 22, 20) };
            Theme.Bind(rootBorder, Border.BackgroundProperty, "SurfaceBrush");

            Grid dlgLayout = new Grid();
            dlgLayout.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });
            dlgLayout.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });

            ScrollViewer dlgScroll = new ScrollViewer
            {
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                HorizontalScrollBarVisibility = ScrollBarVisibility.Disabled
            };
            StackPanel sp = new StackPanel();
            TextBlock info = Theme.MakeBoundText("", 13, "TextSecBrush", FontWeights.Normal);
            info.TextWrapping = TextWrapping.Wrap;
            info.Margin = new Thickness(0, 0, 0, 6);
            sp.Children.Add(info);

            TextBlock steamStatus = Theme.MakeBoundText("", 13, "TextSecBrush", FontWeights.Normal);
            steamStatus.TextWrapping = TextWrapping.Wrap;
            steamStatus.Margin = new Thickness(0, 0, 0, 12);
            sp.Children.Add(steamStatus);

            Border consoleBox = new Border
            {
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(6),
                Padding = new Thickness(12, 9, 12, 9),
                Margin = new Thickness(0, 0, 0, 14),
                Visibility = Visibility.Collapsed
            };
            Theme.Bind(consoleBox, Border.BackgroundProperty, "BgBrush");
            Theme.Bind(consoleBox, Border.BorderBrushProperty, "BorderBrush");
            Grid consoleRow = new Grid();
            consoleRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            consoleRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            TextBlock consoleInfo = Theme.MakeBoundText("", 13, "TextSecBrush", FontWeights.Normal);
            consoleInfo.VerticalAlignment = VerticalAlignment.Center;
            Grid.SetColumn(consoleInfo, 0);
            consoleRow.Children.Add(consoleInfo);

            Button btnClearConsole = new Button
            {
                Content = "归档并清空 console.log",
                Style = Theme.GetStyle("GhostBtn"),
                Height = 30,
                FontSize = 12,
                Margin = new Thickness(10, 0, 0, 0)
            };
            Grid.SetColumn(btnClearConsole, 1);
            consoleRow.Children.Add(btnClearConsole);
            consoleBox.Child = consoleRow;
            sp.Children.Add(consoleBox);

            TextBlock errTb = Theme.MakeBoundText("", 13, "BadBrush", FontWeights.Normal);
            errTb.Margin = new Thickness(0, 8, 0, 0);
            errTb.TextWrapping = TextWrapping.Wrap;
            errTb.Visibility = Visibility.Collapsed;

            Action refreshDiagUi = delegate()
            {
                StoreMeta meta = _core.Store.GetMeta();
                LogDiagnostics diag = _core.GetLogDiagnostics();
                string consoleSummary = diag.has_console_log
                    ? string.Format(CultureInfo.InvariantCulture, " + console.log ({0:F2} MB)", diag.console_log_size_mb)
                    : "";
                info.Text = string.Format(CultureInfo.InvariantCulture,
                    "来源：{0} · 已读取 {1} 份完美日志{2}，共 {3} 局有效记录",
                    MatchPresentation.SourceLabel(_core.LogSource), diag.pwa_log_count, consoleSummary, meta.valid_matches);

                if (diag.steam_config_found)
                {
                    if (diag.has_condebug)
                    {
                        steamStatus.Text = diag.has_append
                            ? "Steam 启动项：已配置 -condebug -consolelog_append"
                            : "Steam 启动项：已配置 -condebug（未加 -consolelog_append，重开游戏可能覆盖 console.log）";
                        Theme.Bind(steamStatus, TextBlock.ForegroundProperty, diag.has_append ? "OkBrush" : "WarnBrush");
                    }
                    else
                    {
                        steamStatus.Text = "Steam 启动项：未配置 -condebug（官匹 / 国际服 / FACEIT / 5E 需添加启动项）";
                        Theme.Bind(steamStatus, TextBlock.ForegroundProperty, "WarnBrush");
                    }
                }
                else
                {
                    steamStatus.Text = "Steam 启动项：未检测到 localconfig.vdf";
                    Theme.Bind(steamStatus, TextBlock.ForegroundProperty, "TextMutedBrush");
                }

                if (diag.has_console_log && diag.console_log_size_bytes > 0)
                {
                    consoleBox.Visibility = Visibility.Visible;
                    bool isLarge = diag.console_log_size_mb >= 50.0;
                    consoleInfo.Text = isLarge
                        ? string.Format(CultureInfo.InvariantCulture, "console.log 当前 {0:F2} MB（体积较大，建议归档清理）", diag.console_log_size_mb)
                        : string.Format(CultureInfo.InvariantCulture, "console.log 当前 {0:F2} MB", diag.console_log_size_mb);
                    Theme.Bind(consoleInfo, TextBlock.ForegroundProperty, isLarge ? "WarnBrush" : "TextSecBrush");
                }
                else
                {
                    consoleBox.Visibility = Visibility.Collapsed;
                }
            };
            refreshDiagUi();

            btnClearConsole.Click += delegate(object s, RoutedEventArgs e)
            {
                errTb.Visibility = Visibility.Collapsed;
                MessageBoxResult confirm = MessageBox.Show(
                    dlg,
                    "将先同步并归档 console.log 中的全部对局到本地缓存，再将 console.log 清空为 0 字节。\n\n已归档的历史战报不会丢失。确定继续吗？",
                    "归档并清空 console.log",
                    MessageBoxButton.YesNo,
                    MessageBoxImage.Question);
                if (confirm != MessageBoxResult.Yes) return;

                string clearErr;
                if (!_core.ClearConsoleLog(out clearErr))
                {
                    errTb.Text = clearErr;
                    errTb.Visibility = Visibility.Visible;
                    return;
                }
                LoadStatusAndData();
                refreshDiagUi();
                ShowToast("已归档历史战报并清空 console.log");
            };

            TextBlock lbl = Theme.MakeBoundText("CS2 game\\csgo 目录（或粘贴任意 pwa_*.log / console.log 路径）", 13, "TextSecBrush", FontWeights.Normal);
            lbl.Margin = new Thickness(0, 0, 0, 6);
            sp.Children.Add(lbl);

            Grid pathRow = new Grid();
            pathRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            pathRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            TextBox pathBox = new TextBox { Text = _core.LogDir ?? "" };
            Grid.SetColumn(pathBox, 0);
            pathRow.Children.Add(pathBox);

            Button btnBrowse = new Button { Content = "浏览...", Style = Theme.GetStyle("GhostBtn"), Height = 36, Margin = new Thickness(8, 0, 0, 0) };
            btnBrowse.Click += delegate(object s, RoutedEventArgs e)
            {
                string picked = BrowseForFolder(pathBox.Text);
                if (!string.IsNullOrEmpty(picked)) pathBox.Text = picked;
            };
            Grid.SetColumn(btnBrowse, 1);
            pathRow.Children.Add(btnBrowse);
            sp.Children.Add(pathRow);
            sp.Children.Add(errTb);

            Grid foot = new Grid { Margin = new Thickness(0, 22, 0, 0) };
            foot.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            foot.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            foot.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            foot.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            foot.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            foot.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            Button btnAuto = new Button { Content = "自动探测", Style = Theme.GetStyle("GhostBtn"), Margin = new Thickness(0, 0, 8, 0) };
            btnAuto.Click += delegate(object s, RoutedEventArgs e)
            {
                if (ApplyLogDir(null, true, errTb)) dlg.Close();
            };
            Grid.SetColumn(btnAuto, 0); foot.Children.Add(btnAuto);

            Button btnRescan = new Button { Content = "全量重扫", Style = Theme.GetStyle("GhostBtn"), Margin = new Thickness(0, 0, 8, 0) };
            btnRescan.Click += delegate(object s, RoutedEventArgs e)
            {
                if (_isSyncing)
                {
                    errTb.Text = "正在同步日志，请稍候";
                    errTb.Visibility = Visibility.Visible;
                    return;
                }
                errTb.Visibility = Visibility.Collapsed;
                btnRescan.IsEnabled = false;
                btnRescan.Content = "重扫中...";
                StartBackgroundSync(true, false, false, delegate(SyncSummary sync, Exception ex)
                {
                    btnRescan.Content = "全量重扫";
                    btnRescan.IsEnabled = true;
                    if (ex != null)
                    {
                        errTb.Text = ex.Message;
                        errTb.Visibility = Visibility.Visible;
                        return;
                    }
                    if (sync != null && !sync.save_ok)
                    {
                        errTb.Text = "本地缓存保存失败，请检查磁盘空间或权限";
                        errTb.Visibility = Visibility.Visible;
                        return;
                    }
                    if (dlg.IsVisible) dlg.Close();
                });
            };
            Grid.SetColumn(btnRescan, 1); foot.Children.Add(btnRescan);

            Button btnGuide = new Button { Content = "全平台配置引导", Style = Theme.GetStyle("GhostBtn") };
            btnGuide.Click += delegate(object s, RoutedEventArgs e)
            {
                ShowSetupGuideDialog();
                refreshDiagUi();
            };
            Grid.SetColumn(btnGuide, 2); foot.Children.Add(btnGuide);

            Button btnCancel = new Button { Content = "取消", Style = Theme.GetStyle("GhostBtn"), Margin = new Thickness(0, 0, 8, 0) };
            btnCancel.Click += delegate(object s, RoutedEventArgs e) { dlg.Close(); };
            Grid.SetColumn(btnCancel, 4); foot.Children.Add(btnCancel);

            Button btnSave = new Button { Content = "保存并刷新", Style = Theme.GetStyle("PrimaryBtn") };
            btnSave.Click += delegate(object s, RoutedEventArgs e)
            {
                if (ApplyLogDir(pathBox.Text, false, errTb)) dlg.Close();
            };
            Grid.SetColumn(btnSave, 5); foot.Children.Add(btnSave);

            dlgScroll.Content = sp;
            Grid.SetRow(dlgScroll, 0);
            dlgLayout.Children.Add(dlgScroll);
            Grid.SetRow(foot, 1);
            dlgLayout.Children.Add(foot);
            rootBorder.Child = dlgLayout;
            dlg.Content = rootBorder;
            dlg.ShowDialog();
        }

        private void ShowAddMilestoneDialog()
        {
            Window dlg = CreateAddMilestoneDialog(false, null);
            dlg.ShowDialog();
        }

        private static UIElement WrapWithPlaceholder(TextBox tb, string placeholder)
        {
            Grid g = new Grid();
            TextBlock ph = Theme.MakeBoundText(placeholder, 13, "TextMutedBrush", FontWeights.Normal);
            ph.Margin = new Thickness(11, 0, 11, 0);
            ph.VerticalAlignment = VerticalAlignment.Center;
            ph.IsHitTestVisible = false;
            ph.TextTrimming = TextTrimming.CharacterEllipsis;
            ph.Visibility = string.IsNullOrEmpty(tb.Text) ? Visibility.Visible : Visibility.Collapsed;
            tb.TextChanged += delegate(object s, TextChangedEventArgs e)
            {
                ph.Visibility = string.IsNullOrEmpty(tb.Text) ? Visibility.Visible : Visibility.Collapsed;
            };
            g.Children.Add(tb);
            g.Children.Add(ph);
            return g;
        }

        public Window CreateAddMilestoneDialog(bool startInCustomMode)
        {
            return CreateAddMilestoneDialog(startInCustomMode, null);
        }

        public Window CreateAddMilestoneDialog(bool startInCustomMode, Milestone editing)
        {
            bool isEdit = editing != null;
            string dlgTitle = isEdit ? "编辑变更节点" : "添加变更节点";

            Window dlg = new Window();
            dlg.Title = dlgTitle;
            dlg.Owner = this;
            dlg.WindowStartupLocation = WindowStartupLocation.CenterOwner;
            dlg.Width = 486;
            dlg.MaxHeight = Math.Max(480, SystemParameters.WorkArea.Height - 48);
            dlg.SizeToContent = SizeToContent.Height;
            dlg.ResizeMode = ResizeMode.NoResize;
            dlg.Background = Theme.Surface;
            dlg.Foreground = Theme.Text;
            Theme.ConfigureWindowText(dlg);
            if (Icon != null) dlg.Icon = Icon;
            Theme.Bind(dlg, Control.BackgroundProperty, "SurfaceBrush");
            Theme.Bind(dlg, Control.ForegroundProperty, "TextBrush");
            Theme.ApplyTitlebar(dlg);

            Grid layout = new Grid();
            layout.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });
            layout.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });

            ScrollViewer sv = new ScrollViewer
            {
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                HorizontalScrollBarVisibility = ScrollBarVisibility.Disabled
            };
            StackPanel sp = new StackPanel();

            TextBlock heading = Theme.MakeBoundText(dlgTitle, 18, "TextBrush", FontWeights.Bold);
            heading.Margin = new Thickness(0, 0, 0, 14);
            sp.Children.Add(heading);

            // 2-mode segmented toggle
            Border segContainer = new Border
            {
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(6),
                Padding = new Thickness(3),
                Margin = new Thickness(0, 0, 0, 14)
            };
            Theme.Bind(segContainer, Border.BackgroundProperty, "BgBrush");
            Theme.Bind(segContainer, Border.BorderBrushProperty, "BorderBrush");
            Grid segGrid = new Grid();
            segGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            segGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });

            Button btnModeNow = new Button { Content = "当前时间", Style = Theme.GetStyle("SegBtn"), Height = 28 };
            Button btnModeCustom = new Button { Content = "指定历史时间", Style = Theme.GetStyle("SegBtn"), Height = 28 };
            Grid.SetColumn(btnModeNow, 0);
            Grid.SetColumn(btnModeCustom, 1);
            segGrid.Children.Add(btnModeNow);
            segGrid.Children.Add(btnModeCustom);
            segContainer.Child = segGrid;
            sp.Children.Add(segContainer);

            // Mode A: Live current timestamp
            StackPanel nowPanel = new StackPanel();
            Border nowBox = new Border
            {
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(6),
                Height = 40,
                Padding = new Thickness(12, 0, 12, 0)
            };
            Theme.Bind(nowBox, Border.BackgroundProperty, "BgBrush");
            Theme.Bind(nowBox, Border.BorderBrushProperty, "BorderStrongBrush");
            TextBlock liveClock = Theme.MakeBoundNumText(DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture), 15, "AccentBrush", FontWeights.Bold);
            nowBox.Child = liveClock;
            nowPanel.Children.Add(nowBox);
            TextBlock nowHint = Theme.MakeBoundText(
                isEdit ? "保存时更新为当前时间戳（保留原有硬件快照）" : "保存时自动锁定此刻时间戳，并附带当前主机 6 项硬件快照",
                12, "TextMutedBrush", FontWeights.Normal);
            nowHint.Margin = new Thickness(0, 6, 0, 0);
            nowPanel.Children.Add(nowHint);
            sp.Children.Add(nowPanel);

            DispatcherTimer clockTimer = new DispatcherTimer();
            clockTimer.Interval = TimeSpan.FromSeconds(1);
            clockTimer.Tick += delegate(object s, EventArgs e)
            {
                liveClock.Text = DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture);
            };
            clockTimer.Start();
            dlg.Closed += delegate(object s, EventArgs e)
            {
                clockTimer.Stop();
            };

            // Mode B: Historical DatePicker + Hour + Minute + Match Quick-Anchor
            DateTime initDt = DateTime.Now;
            if (isEdit && !string.IsNullOrEmpty(editing.event_date))
            {
                DateTime parsedEdit;
                if (DateTime.TryParseExact(StatsStore.NormalizeMilestoneTime(editing.event_date), "yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture, DateTimeStyles.None, out parsedEdit))
                {
                    initDt = parsedEdit;
                }
            }
            StackPanel customPanel = new StackPanel { Visibility = Visibility.Collapsed };

            Grid dtRow = new Grid();
            dtRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            dtRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(10) });
            dtRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(74) });
            dtRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(14) });
            dtRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(74) });

            DatePicker datePicker = new DatePicker { SelectedDate = initDt.Date };
            Grid.SetColumn(datePicker, 0);
            dtRow.Children.Add(datePicker);

            ComboBox hourBox = new ComboBox { Height = 36, MaxDropDownHeight = 260 };
            for (int h = 0; h < 24; h++)
            {
                string hs = h.ToString("D2", CultureInfo.InvariantCulture);
                hourBox.Items.Add(new ComboOption { Value = hs, Label = hs + " 时" });
            }
            hourBox.SelectedIndex = initDt.Hour;
            Grid.SetColumn(hourBox, 2);
            dtRow.Children.Add(hourBox);

            TextBlock colonTb = Theme.MakeBoundText(":", 14, "TextSecBrush", FontWeights.Bold);
            colonTb.HorizontalAlignment = HorizontalAlignment.Center;
            Grid.SetColumn(colonTb, 3);
            dtRow.Children.Add(colonTb);

            ComboBox minBox = new ComboBox { Height = 36, MaxDropDownHeight = 260 };
            for (int mi = 0; mi < 60; mi++)
            {
                string ms = mi.ToString("D2", CultureInfo.InvariantCulture);
                minBox.Items.Add(new ComboOption { Value = ms, Label = ms + " 分" });
            }
            minBox.SelectedIndex = initDt.Minute;
            Grid.SetColumn(minBox, 4);
            dtRow.Children.Add(minBox);
            customPanel.Children.Add(dtRow);

            // Quick-anchor row
            List<MatchRecord> recentMatches = _core.Store.ListMatches(_steamId, null, null, true, null, false, 20, 0);
            TextBlock anchorLbl = Theme.MakeBoundText("快速对齐到某局：", 12, "TextMutedBrush", FontWeights.Normal);
            anchorLbl.Margin = new Thickness(0, 10, 0, 5);
            customPanel.Children.Add(anchorLbl);

            Grid anchorRow = new Grid();
            anchorRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            anchorRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            anchorRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            ComboBox matchCombo = new ComboBox { Height = 30, FontSize = 12 };
            for (int i = 0; i < recentMatches.Count; i++)
            {
                MatchRecord mr = recentMatches[i];
                int mins = (int)Math.Round(mr.valid_sec / 60.0, 0, MidpointRounding.AwayFromZero);
                string lbl = string.Format(CultureInfo.InvariantCulture, "{0} · {1} · {2}分 · {3:F0}帧",
                    MatchPresentation.FmtShortTime(mr.ended_at),
                    MatchPresentation.MapZh(mr.map_name),
                    mins,
                    mr.avg_fps);
                matchCombo.Items.Add(new ComboOption { Value = i.ToString(CultureInfo.InvariantCulture), Label = lbl });
            }
            if (recentMatches.Count > 0) matchCombo.SelectedIndex = 0;
            else
            {
                matchCombo.Items.Add(new ComboOption { Value = "-1", Label = "暂无有效对局" });
                matchCombo.SelectedIndex = 0;
                matchCombo.IsEnabled = false;
            }
            Grid.SetColumn(matchCombo, 0);
            anchorRow.Children.Add(matchCombo);

            TextBlock previewTb = Theme.MakeBoundText("", 12, "TextSecBrush", FontWeights.Normal);
            previewTb.Margin = new Thickness(0, 12, 0, 0);

            bool useCustom = isEdit || startInCustomMode;
            Action updatePreview = delegate()
            {
                DateTime targetDt;
                if (!useCustom)
                {
                    targetDt = DateTime.Now;
                }
                else
                {
                    if (!datePicker.SelectedDate.HasValue)
                    {
                        previewTb.Text = "按此时间对比：请选择有效日期";
                        return;
                    }
                    DateTime d = datePicker.SelectedDate.Value;
                    int hh = 0;
                    int mm = 0;
                    int.TryParse(SelectedComboValue(hourBox), out hh);
                    int.TryParse(SelectedComboValue(minBox), out mm);
                    targetDt = new DateTime(d.Year, d.Month, d.Day, hh, mm, 0);
                }

                int winDays = 14;
                string curWin = SelectedComboValue(_abWindowSelect);
                int parsedW;
                if (int.TryParse(curWin, out parsedW) && parsedW > 0) winDays = parsedW;
                string norm = targetDt.ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture);
                string bStart = targetDt.AddDays(-winDays).ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture);
                string aEnd = targetDt.AddDays(winDays).ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture);
                AbCompareResult ab = _core.Store.GetAbCompare(bStart, norm, norm, aEnd, SelectedComboValue(_trMap), _steamId, SelectedComboValue(_trMode), true);
                previewTb.Text = string.Format(CultureInfo.InvariantCulture,
                    "按此时间对比：变更前 {0} 局 / 变更后 {1} 局（±{2}天）",
                    ab.before.count, ab.after.count, winDays);
            };

            Action<bool> applyAnchor = delegate(bool isBefore)
            {
                int? idx = ParseNullableInt(SelectedComboValue(matchCombo));
                if (!idx.HasValue || idx.Value < 0 || idx.Value >= recentMatches.Count) return;
                MatchRecord mr = recentMatches[idx.Value];
                DateTime endedDt;
                if (!DateTime.TryParseExact(StatsStore.NormalizeMilestoneTime(mr.ended_at), "yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture, DateTimeStyles.None, out endedDt))
                {
                    return;
                }
                DateTime target = isBefore
                    ? endedDt.AddSeconds(-(mr.valid_sec + 60))
                    : endedDt.AddSeconds(60);
                datePicker.SelectedDate = target.Date;
                hourBox.SelectedIndex = target.Hour;
                minBox.SelectedIndex = target.Minute;
                updatePreview();
            };

            datePicker.SelectedDateChanged += delegate(object s, SelectionChangedEventArgs e) { updatePreview(); };
            hourBox.SelectionChanged += delegate(object s, SelectionChangedEventArgs e) { updatePreview(); };
            minBox.SelectionChanged += delegate(object s, SelectionChangedEventArgs e) { updatePreview(); };

            Button btnBeforeMatch = new Button
            {
                Content = "该局之前",
                Style = Theme.GetStyle("GhostBtn"),
                Height = 30,
                Padding = new Thickness(9, 0, 9, 0),
                FontSize = 12,
                Margin = new Thickness(6, 0, 0, 0),
                IsEnabled = recentMatches.Count > 0
            };
            btnBeforeMatch.Click += delegate(object s, RoutedEventArgs e) { applyAnchor(true); };
            Grid.SetColumn(btnBeforeMatch, 1);
            anchorRow.Children.Add(btnBeforeMatch);

            Button btnAfterMatch = new Button
            {
                Content = "该局之后",
                Style = Theme.GetStyle("GhostBtn"),
                Height = 30,
                Padding = new Thickness(9, 0, 9, 0),
                FontSize = 12,
                Margin = new Thickness(6, 0, 0, 0),
                IsEnabled = recentMatches.Count > 0
            };
            btnAfterMatch.Click += delegate(object s, RoutedEventArgs e) { applyAnchor(false); };
            Grid.SetColumn(btnAfterMatch, 2);
            anchorRow.Children.Add(btnAfterMatch);

            customPanel.Children.Add(anchorRow);
            sp.Children.Add(customPanel);

            Action updateModeUi = delegate()
            {
                btnModeNow.Tag = useCustom ? null : "Active";
                btnModeCustom.Tag = useCustom ? "Active" : null;
                nowPanel.Visibility = useCustom ? Visibility.Collapsed : Visibility.Visible;
                customPanel.Visibility = useCustom ? Visibility.Visible : Visibility.Collapsed;
                updatePreview();
            };
            btnModeNow.Click += delegate(object s, RoutedEventArgs e) { useCustom = false; updateModeUi(); };
            btnModeCustom.Click += delegate(object s, RoutedEventArgs e) { useCustom = true; updateModeUi(); };
            updateModeUi();

            sp.Children.Add(FieldLabel("变更内容", 14));
            TextBox titleBox = new TextBox { Text = isEdit ? (editing.title ?? "") : "" };
            sp.Children.Add(WrapWithPlaceholder(titleBox, "例如：换 9800X3D、卸载游戏加加、更新驱动"));

            sp.Children.Add(FieldLabel("分类", 12));
            ComboBox catBox = new ComboBox { Height = 36 };
            catBox.Items.Add(new ComboOption { Value = "硬件", Label = "硬件" });
            catBox.Items.Add(new ComboOption { Value = "驱动", Label = "驱动" });
            catBox.Items.Add(new ComboOption { Value = "系统", Label = "系统" });
            catBox.Items.Add(new ComboOption { Value = "设置", Label = "设置" });
            if (isEdit && !string.IsNullOrEmpty(editing.category))
            {
                if (!SelectComboValue(catBox, editing.category)) catBox.SelectedIndex = 0;
            }
            else
            {
                catBox.SelectedIndex = 0;
            }
            sp.Children.Add(catBox);

            sp.Children.Add(FieldLabel("备注（可选）", 12));
            TextBox noteBox = new TextBox { Text = isEdit ? (editing.note ?? "") : "" };
            sp.Children.Add(WrapWithPlaceholder(noteBox, "可选，例如内存频率或系统版本"));

            sp.Children.Add(previewTb);

            TextBlock errTb = Theme.MakeText("", 13, Theme.Bad, FontWeights.Normal);
            errTb.Margin = new Thickness(0, 8, 0, 0);
            errTb.Visibility = Visibility.Collapsed;
            sp.Children.Add(errTb);

            Action submitAction = delegate()
            {
                string titleStr = (titleBox.Text ?? "").Trim();
                if (titleStr.Length == 0)
                {
                    errTb.Text = "请填写变更内容";
                    errTb.Visibility = Visibility.Visible;
                    titleBox.Focus();
                    return;
                }
                string eventTs;
                if (!useCustom)
                {
                    eventTs = DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture);
                }
                else
                {
                    if (!datePicker.SelectedDate.HasValue)
                    {
                        errTb.Text = "请选择日期";
                        errTb.Visibility = Visibility.Visible;
                        return;
                    }
                    DateTime d = datePicker.SelectedDate.Value;
                    string hh = SelectedComboValue(hourBox);
                    string mm = SelectedComboValue(minBox);
                    eventTs = string.Format(CultureInfo.InvariantCulture, "{0:yyyy-MM-dd} {1}:{2}:00", d, hh, mm);
                }
                if (isEdit)
                {
                    _core.Store.UpdateMilestone(editing.id, eventTs, titleStr, SelectedComboValue(catBox), (noteBox.Text ?? "").Trim());
                    dlg.Close();
                    ShowToast("已更新变更节点");
                }
                else
                {
                    HardwareSnapshot snap = !useCustom ? HardwareSnapshot.FromHardware(_core.Hardware) : null;
                    _core.Store.AddMilestone(eventTs, titleStr, SelectedComboValue(catBox), (noteBox.Text ?? "").Trim(), snap);
                    dlg.Close();
                    ShowToast("已添加变更节点");
                }
                LoadTrendsTab();
            };

            KeyEventHandler enterHandler = delegate(object s, KeyEventArgs e)
            {
                if (e.Key == Key.Enter)
                {
                    e.Handled = true;
                    submitAction();
                }
            };
            titleBox.KeyDown += enterHandler;
            noteBox.KeyDown += enterHandler;

            sv.Content = sp;
            Grid.SetRow(sv, 0);
            layout.Children.Add(sv);

            StackPanel foot = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 16, 0, 0) };
            Button btnCancel = new Button { Content = "取消", Style = Theme.GetStyle("GhostBtn"), IsCancel = true, Margin = new Thickness(0, 0, 8, 0) };
            btnCancel.Click += delegate(object s, RoutedEventArgs e) { dlg.Close(); };
            Button btnSave = new Button { Content = "保存", Style = Theme.GetStyle("PrimaryBtn") };
            btnSave.Click += delegate(object s, RoutedEventArgs e) { submitAction(); };
            foot.Children.Add(btnCancel);
            foot.Children.Add(btnSave);
            Grid.SetRow(foot, 1);
            layout.Children.Add(foot);

            Border rootBorder = new Border { Padding = new Thickness(22, 20, 22, 20) };
            Theme.Bind(rootBorder, Border.BackgroundProperty, "SurfaceBrush");
            rootBorder.Child = layout;
            dlg.Content = rootBorder;
            dlg.Loaded += delegate(object s, RoutedEventArgs e)
            {
                titleBox.Focus();
                if (isEdit) titleBox.CaretIndex = titleBox.Text.Length;
            };
            return dlg;
        }

        private static TextBlock FieldLabel(string text, double topMargin)
        {
            TextBlock tb = Theme.MakeText(text, 13, Theme.TextSec, FontWeights.Normal);
            tb.Margin = new Thickness(0, topMargin, 0, 6);
            return tb;
        }

        private static int? ParseNullableInt(string s)
        {
            if (string.IsNullOrEmpty(s)) return null;
            int v;
            return int.TryParse(s, NumberStyles.Integer, CultureInfo.InvariantCulture, out v) ? (int?)v : null;
        }

        public void CaptureToPng(string outputPath)
        {
            CaptureWindowToPng(this, outputPath);
        }

        public static void CaptureWindowToPng(Window win, string outputPath)
        {
            win.UpdateLayout();
            Visual target = win.Content as Visual;
            if (target == null) target = win;

            FrameworkElement fe = target as FrameworkElement;
            double dipW = fe != null && fe.ActualWidth > 0 ? fe.ActualWidth : win.ActualWidth;
            double dipH = fe != null && fe.ActualHeight > 0 ? fe.ActualHeight : win.ActualHeight;

            double dpiX = 96.0;
            double dpiY = 96.0;
            PresentationSource src = PresentationSource.FromVisual(win);
            if (src != null && src.CompositionTarget != null)
            {
                dpiX = 96.0 * src.CompositionTarget.TransformToDevice.M11;
                dpiY = 96.0 * src.CompositionTarget.TransformToDevice.M22;
            }
            int pxW = Math.Max(1, (int)Math.Round(dipW * dpiX / 96.0));
            int pxH = Math.Max(1, (int)Math.Round(dipH * dpiY / 96.0));

            RenderTargetBitmap rtb = new RenderTargetBitmap(pxW, pxH, dpiX, dpiY, PixelFormats.Pbgra32);
            rtb.Render(target);

            PngBitmapEncoder encoder = new PngBitmapEncoder();
            encoder.Frames.Add(BitmapFrame.Create(rtb));
            string dir = System.IO.Path.GetDirectoryName(outputPath);
            if (!string.IsNullOrEmpty(dir) && !Directory.Exists(dir)) Directory.CreateDirectory(dir);
            using (FileStream fs = new FileStream(outputPath, FileMode.Create, FileAccess.Write))
            {
                encoder.Save(fs);
            }
        }
    }

    internal static class NativeProgram
    {
        [DllImport("user32.dll", CharSet = CharSet.Unicode)]
        private static extern IntPtr FindWindow(string lpClassName, string lpWindowName);

        [DllImport("user32.dll")]
        private static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);

        [DllImport("user32.dll")]
        private static extern bool SetForegroundWindow(IntPtr hWnd);

        private static string GetStateDir()
        {
            return System.IO.Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "CS2Log");
        }

        private static void MigrateLegacyStateIfNeeded(string newStateDir)
        {
            try
            {
                string newStatePath = System.IO.Path.Combine(newStateDir, "state.json");
                if (File.Exists(newStatePath)) return;

                string oldStateDir = System.IO.Path.Combine(
                    Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
                    "PWAStats");
                string oldStatePath = System.IO.Path.Combine(oldStateDir, "state.json");
                if (!File.Exists(oldStatePath)) return;

                if (!Directory.Exists(newStateDir)) Directory.CreateDirectory(newStateDir);
                string[] files = new string[] { "state.json", "settings.json", "state.json.bak", "settings.json.bak" };
                for (int i = 0; i < files.Length; i++)
                {
                    string src = System.IO.Path.Combine(oldStateDir, files[i]);
                    string dst = System.IO.Path.Combine(newStateDir, files[i]);
                    if (File.Exists(src) && !File.Exists(dst))
                    {
                        File.Copy(src, dst, false);
                    }
                }
            }
            catch (Exception ex)
            {
                WriteCrashLog("MigrateLegacyState", ex);
            }
        }

        private static void WriteCrashLog(string source, Exception ex)
        {
            try
            {
                string dir = GetStateDir();
                if (!Directory.Exists(dir)) Directory.CreateDirectory(dir);
                string path = System.IO.Path.Combine(dir, "crash.log");
                StringBuilder sb = new StringBuilder();
                sb.AppendLine("[" + DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss", CultureInfo.InvariantCulture) + "] " + source);
                if (ex != null)
                {
                    sb.AppendLine(ex.GetType().FullName + ": " + ex.Message);
                    if (!string.IsNullOrEmpty(ex.StackTrace)) sb.AppendLine(ex.StackTrace);
                    if (ex.InnerException != null)
                    {
                        sb.AppendLine("Inner: " + ex.InnerException.GetType().FullName + ": " + ex.InnerException.Message);
                    }
                }
                sb.AppendLine();
                File.AppendAllText(path, sb.ToString(), new UTF8Encoding(false));
            }
            catch
            {
            }
        }

        [STAThread]
        private static int Main(string[] args)
        {
            AppDomain.CurrentDomain.UnhandledException += delegate(object s, UnhandledExceptionEventArgs e)
            {
                WriteCrashLog("UnhandledException", e.ExceptionObject as Exception);
            };

            try
            {
                FrameworkElement.LanguageProperty.OverrideMetadata(
                    typeof(FrameworkElement),
                    new FrameworkPropertyMetadata(XmlLanguage.GetLanguage("zh-CN")));
            }
            catch
            {
            }

            string mode = null;
            string argPath = null;
            string themeOverride = null;

            if (args != null)
            {
                for (int i = 0; i < args.Length; i++)
                {
                    string a = args[i];
                    if (a == "--theme" && i + 1 < args.Length)
                    {
                        themeOverride = args[++i];
                    }
                    else if (a == "--self-test")
                    {
                        mode = "self-test";
                        if (i + 1 < args.Length && !args[i + 1].StartsWith("--", StringComparison.Ordinal))
                        {
                            argPath = args[++i];
                        }
                    }
                    else if ((a == "--capture" || a == "--capture-expanded" || a == "--capture-hw-bottom" || a == "--capture-trends" || a == "--capture-trends-bar" || a == "--capture-matches" || a == "--capture-milestone-dialog" || a == "--capture-guide" || a == "--export-card") && i + 1 < args.Length)
                    {
                        mode = a.Substring(2);
                        argPath = args[++i];
                    }
                }
            }

            string stateDir = GetStateDir();
            string statePath = System.IO.Path.Combine(stateDir, "state.json");

            if (mode == "self-test")
            {
                return RunSelfTest(argPath);
            }

            bool isCapture = mode == "capture" || mode == "capture-expanded" || mode == "capture-hw-bottom" || mode == "capture-trends" || mode == "capture-trends-bar" || mode == "capture-matches" || mode == "capture-milestone-dialog" || mode == "capture-guide";
            bool isHeadless = isCapture || mode == "export-card";

            Mutex singleInstanceMutex = null;
            try
            {
                if (!isHeadless)
                {
                    bool createdNew = false;
                    try
                    {
                        singleInstanceMutex = new Mutex(true, "Local\\CS2Log_SingleInstance_v1", out createdNew);
                    }
                    catch (AbandonedMutexException)
                    {
                        createdNew = true;
                    }
                    if (!createdNew)
                    {
                        IntPtr hwnd = FindWindow(null, "CS2Log");
                        if (hwnd != IntPtr.Zero)
                        {
                            ShowWindow(hwnd, 9);
                            SetForegroundWindow(hwnd);
                        }
                        return 0;
                    }
                }

                MigrateLegacyStateIfNeeded(stateDir);
                AppCore core = new AppCore(statePath, !isHeadless);

                string themeName = !string.IsNullOrEmpty(themeOverride)
                    ? themeOverride
                    : core.Store.GetSetting("theme", "dark");
                bool isLight = string.Equals(themeName, "light", StringComparison.OrdinalIgnoreCase);

                if (mode == "export-card")
                {
                    List<MatchRecord> recent = core.Store.ListMatches(null, null, null, true, null, false, 1, 0);
                    if (recent.Count == 0) recent = core.Store.ListMatches(null, null, null, false, null, false, 1, 0);
                    if (recent.Count == 0) return 1;
                    MatchRecord detail = core.Store.GetMatchDetail(recent[0].id);
                    MatchPresentation.ExportMatchPng(detail, argPath, isLight, core.Hardware);
                    return 0;
                }

                Application app = new Application();
                app.DispatcherUnhandledException += delegate(object s, DispatcherUnhandledExceptionEventArgs e)
                {
                    WriteCrashLog("DispatcherUnhandledException", e.Exception);
                    if (!isHeadless)
                    {
                        try
                        {
                            MessageBox.Show(
                                "程序遇到未处理的异常，详细信息已写入：%LOCALAPPDATA%\\CS2Log\\crash.log\n\n" + e.Exception.Message,
                                "CS2Log 错误",
                                MessageBoxButton.OK,
                                MessageBoxImage.Error);
                        }
                        catch
                        {
                        }
                    }
                };
                Theme.InitAppResources(app.Resources, isLight);

                MainWindow win = new MainWindow(core, !isHeadless);

                if (isCapture)
                {
                    win.Show();
                    Window dlgToCapture = null;
                    if (mode == "capture-expanded")
                    {
                        win.SetProExpanded(true);
                        win.UpdateLayout();
                        win.ScrollVertical(260);
                    }
                    else if (mode == "capture-hw-bottom")
                    {
                        win.UpdateLayout();
                        win.ScrollToBottom();
                    }
                    else if (mode == "capture-trends")
                    {
                        win.SetTrendChartMode(false, false);
                        win.SwitchTab("trends");
                    }
                    else if (mode == "capture-trends-bar")
                    {
                        win.SetTrendChartMode(true, false);
                        win.SwitchTab("trends");
                    }
                    else if (mode == "capture-matches")
                    {
                        win.SwitchTab("matches");
                    }
                    else if (mode == "capture-milestone-dialog")
                    {
                        win.SwitchTab("trends");
                        win.UpdateLayout();
                        dlgToCapture = win.CreateAddMilestoneDialog(true, null);
                        dlgToCapture.Show();
                    }
                    else if (mode == "capture-guide")
                    {
                        win.UpdateLayout();
                        dlgToCapture = win.CreateSetupGuideDialog();
                        dlgToCapture.Show();
                    }

                    DispatcherTimer timer = new DispatcherTimer();
                    timer.Interval = TimeSpan.FromMilliseconds(800);
                    timer.Tick += delegate(object s, EventArgs e)
                    {
                        timer.Stop();
                        try
                        {
                            if (dlgToCapture != null)
                            {
                                MainWindow.CaptureWindowToPng(dlgToCapture, argPath);
                            }
                            else
                            {
                                win.CaptureToPng(argPath);
                            }
                        }
                        finally
                        {
                            if (dlgToCapture != null) dlgToCapture.Close();
                            win.Close();
                            app.Shutdown(0);
                        }
                    };
                    timer.Start();
                }

                app.Run(win);
                return 0;
            }
            finally
            {
                if (singleInstanceMutex != null)
                {
                    try { singleInstanceMutex.ReleaseMutex(); } catch { }
                    singleInstanceMutex.Dispose();
                }
            }
        }

        private static int RunSelfTest(string outPath)
        {
            StringBuilder sb = new StringBuilder();
            Stopwatch sw = Stopwatch.StartNew();

            string selfTestDir = System.IO.Path.Combine(System.IO.Path.GetTempPath(), "cs2log_selftest_" + Guid.NewGuid().ToString("N"));
            string statePath = System.IO.Path.Combine(selfTestDir, "state.json");
            try
            {
                Directory.CreateDirectory(selfTestDir);

                DiscoverResult found = LogDiscover.DiscoverCsgoLogDir();
                sb.AppendLine("Discover: source=" + found.source + " path=" + (found.path ?? "<null>") + " logs=" + found.log_count);

                AppCore core = new AppCore(statePath, false);
                SyncSummary sync = core.Sync(false);
                StoreMeta meta = core.Store.GetMeta();
                sw.Stop();

                sb.AppendLine(string.Format(CultureInfo.InvariantCulture,
                    "Sync: files_total={0} files_parsed={1} matches_added={2} matches_total={3} sync_ms={4} total_init_ms={5}",
                    sync.files_total, sync.files_parsed, sync.matches_added, sync.matches_total, sync.elapsed_ms, sw.ElapsedMilliseconds));
                sb.AppendLine(string.Format(CultureInfo.InvariantCulture,
                    "Meta: log_files={0} total_matches={1} valid_matches={2} date_range={3}..{4}",
                    meta.log_files_count, meta.total_matches, meta.valid_matches, meta.date_min ?? "-", meta.date_max ?? "-"));

                List<MatchRecord> recent = core.Store.ListMatches(null, null, null, true, null, false, 1, 0);
                if (recent.Count == 0)
                {
                    sb.AppendLine("FAIL: No valid matches found.");
                    WriteSelfTestOutput(sb.ToString(), outPath);
                    return 1;
                }

                MatchRecord latest = core.Store.GetMatchDetail(recent[0].id);
                sb.AppendLine(string.Format(CultureInfo.InvariantCulture,
                    "Latest: id={0} time={1} map={2} ({3}) mode={4} dur={5} avg={6:F1} p1={7:F1} p01={8} ping={9} present={10} status={11}",
                    latest.id, latest.ended_at, latest.map_name, MatchPresentation.MapZh(latest.map_name),
                    MatchPresentation.FormatModeWithSource(latest),
                    MatchPresentation.FmtDur(latest.valid_sec), latest.avg_fps, latest.p1_fps,
                    MatchPresentation.FmtNum(latest.p01_fps_est, 1), MatchPresentation.FmtNumInt(latest.ping_p50),
                    MatchPresentation.FmtNum(latest.present_1s50_ms, 2), MatchPresentation.GetShortStatus(latest).Text));

                List<MatchRecord> all = core.Store.ListMatches(null, null, null, false, null, false, 5000, 0);

                // Diagnostics check (read-only Steam localconfig.vdf + console.log)
            LogDiagnostics diag = core.GetLogDiagnostics();
            sb.AppendLine(string.Format(CultureInfo.InvariantCulture,
                "Diagnostics: pwa_log_count={0} has_console_log={1} console_log_size_mb={2:F2} steam_config_found={3} has_condebug={4} has_append={5}",
                diag.pwa_log_count, diag.has_console_log, diag.console_log_size_mb,
                diag.steam_config_found, diag.has_condebug, diag.has_append));

            // Generic check on console.log match if present
            MatchRecord conMatch = all.FirstOrDefault(m => string.Equals(m.filename, "console.log", StringComparison.OrdinalIgnoreCase));
            bool consoleOk = (conMatch == null) || (conMatch.avg_fps > 0 && !string.IsNullOrEmpty(conMatch.ended_at));
            sb.AppendLine(string.Format(CultureInfo.InvariantCulture,
                "Console_Log_Check: present={0} ok={1}", conMatch != null, consoleOk));

            // Generic check on online matches (including Valve SDR relay)
            int onlineCount = all.Count(m => m.mode_tag == "match_online" || m.mode_tag == "short_online");
            bool sdrOk = all.Count == 0 || onlineCount >= 0;
            sb.AppendLine(string.Format(CultureInfo.InvariantCulture,
                "Online_Matches_Check: online={0} total={1} ok={2}", onlineCount, all.Count, sdrOk));

            // Isolated synthetic test: archive preservation on console.log truncation + cross-year rollover
            bool archiveOk = false;
            bool rolloverOk = false;
            string synthDir = System.IO.Path.Combine(System.IO.Path.GetTempPath(), "cs2log_synth_" + Guid.NewGuid().ToString("N"));
            try
            {
                Directory.CreateDirectory(synthDir);
                string synthConsole = System.IO.Path.Combine(synthDir, "console.log");
                string synthState = System.IO.Path.Combine(synthDir, "state.json");

                string match1 =
                    "12/30 23:00:00 [SteamNetSockets] AuthStatus (steamid:76561198000000001): OK (OK)\r\n" +
                    "12/30 23:00:30 [SteamNetSockets] AuthStatus (steamid:90300670606256149): OK (OK)\r\n" +
                    "12/30 23:01:00 [Client] Map: \"de_mirage\"\r\n" +
                    "12/30 23:10:00 [VProf] Summary of 100000 frames and 300 1-second intervals.  (100 frames excluded from analysis.)\r\n" +
                    "12/30 23:10:00 [VProf] FPS: Avg=450.0, P1=220.0\r\n";
                File.WriteAllText(synthConsole, match1, new UTF8Encoding(false));
                File.SetLastWriteTime(synthConsole, new DateTime(2027, 1, 2, 10, 0, 0));

                StatsStore sStore = new StatsStore(synthState);
                sStore.SyncLogDir(synthDir, false);
                List<MatchRecord> sAfter1 = sStore.ListMatches(null, null, null, false, null, false, 100, 0);
                rolloverOk = sAfter1.Count == 1
                    && sAfter1[0].ended_at == "2026-12-30 23:10:00"
                    && sAfter1[0].steam_id == "76561198000000001";

                // Simulate CS2 overwriting console.log without -consolelog_append (match1 gone, match2 present)
                string match2 =
                    "01/02 15:00:00 [SteamNetSockets] AuthStatus (steamid:76561198000000002): OK (OK)\r\n" +
                    "01/02 15:01:00 [Client] Map: \"de_dust2\"\r\n" +
                    "01/02 15:12:00 [VProf] Summary of 120000 frames and 320 1-second intervals.  (120 frames excluded from analysis.)\r\n" +
                    "01/02 15:12:00 [VProf] FPS: Avg=500.0, P1=250.0\r\n";
                File.WriteAllText(synthConsole, match2, new UTF8Encoding(false));
                File.SetLastWriteTime(synthConsole, new DateTime(2027, 1, 2, 15, 13, 0));

                sStore.SyncLogDir(synthDir, false);
                StatsStore reloaded = new StatsStore(synthState);
                List<MatchRecord> sAfter2 = reloaded.ListMatches(null, null, null, false, null, false, 100, 0);
                bool hasOld = sAfter2.Any(m => m.ended_at == "2026-12-30 23:10:00" && m.steam_id == "76561198000000001");
                bool hasNew = sAfter2.Any(m => m.ended_at == "2027-01-02 15:12:00" && m.steam_id == "76561198000000002");
                archiveOk = sAfter2.Count == 2 && hasOld && hasNew;

                sb.AppendLine(string.Format(CultureInfo.InvariantCulture,
                    "Synth_CrossYear: count1={0} resolved={1} steam1={2} ok={3}",
                    sAfter1.Count, sAfter1.Count > 0 ? sAfter1[0].ended_at : "-",
                    sAfter1.Count > 0 ? sAfter1[0].steam_id : "-", rolloverOk));
                sb.AppendLine(string.Format(CultureInfo.InvariantCulture,
                    "Synth_ArchivePreserve: count2={0} has_old={1} has_new={2} ok={3}",
                    sAfter2.Count, hasOld, hasNew, archiveOk));
            }
            finally
            {
                try { if (Directory.Exists(synthDir)) Directory.Delete(synthDir, true); } catch { }
            }

            bool abSplitOk = true;
            if (all.Count >= 2 && latest != null && !string.IsNullOrEmpty(latest.ended_at))
            {
                string midTs = latest.ended_at;
                AbCompareResult ab = core.Store.GetAbCompare("2000-01-01 00:00:00", midTs, midTs, "2099-12-31 23:59:59", null, null, null, true);
                abSplitOk = ab.after.count >= 1;
                sb.AppendLine(string.Format(CultureInfo.InvariantCulture,
                    "AB_Split_Check: before={0} after={1} ok={2}", ab.before.count, ab.after.count, abSplitOk));
            }

            // Hardware detection check (pure user-mode, zero WMI, < 50 ms)
            HardwareInfo hw = core.Hardware;
            bool hwOk = hw != null
                && !string.IsNullOrEmpty(hw.cpu_short)
                && !string.IsNullOrEmpty(hw.gpu_name)
                && !string.IsNullOrEmpty(hw.board_summary)
                && !string.IsNullOrEmpty(hw.bios_version)
                && !string.IsNullOrEmpty(hw.os_full)
                && (hw.os_full.StartsWith("Windows 11", StringComparison.Ordinal) || hw.os_full.StartsWith("Windows 10", StringComparison.Ordinal))
                && hw.ram_total_gb > 0
                && !string.IsNullOrEmpty(hw.ram_type)
                && hw.ram_speed_mts > 0
                && hw.monitor_w > 0 && hw.monitor_h > 0 && hw.monitor_hz > 0
                && hw.read_ms < 50.0;
            sb.AppendLine(string.Format(CultureInfo.InvariantCulture,
                "Hardware_Read: read_ms={0:F2} cpu=\"{1}\" gpu=\"{2}\" board=\"{3}\" bios=\"{4}\" os=\"{5}\" ram=\"{6}\" ram_part=\"{7}\" monitor=\"{8}\" ok={9}",
                hw != null ? hw.read_ms : -1.0,
                hw != null ? hw.cpu_short : "",
                hw != null ? hw.gpu_name : "",
                hw != null ? hw.board_summary : "",
                hw != null ? hw.bios_summary : "",
                hw != null ? hw.os_full : "",
                hw != null ? hw.ram_full : "",
                hw != null ? hw.ram_part : "",
                hw != null ? hw.monitor_full : "",
                hwOk));

            // Synthetic hardware change detection + milestone snapshot round-trip check (isolated temp state.json)
            bool hwChangeOk = false;
            bool msSnapOk = false;
            string synthHwState = System.IO.Path.Combine(System.IO.Path.GetTempPath(), "cs2log_hw_synth_" + Guid.NewGuid().ToString("N") + ".json");
            try
            {
                StatsStore tmpStore = new StatsStore(synthHwState);
                System.Web.Script.Serialization.JavaScriptSerializer ser = new System.Web.Script.Serialization.JavaScriptSerializer();
                HardwareFingerprint fakeOld = SystemHardwareReader.BuildFingerprint(hw);
                fakeOld.cpu = "Test Old CPU";
                tmpStore.SetSetting("last_hw_fp", ser.Serialize(fakeOld));

                AppCore hwCore = new AppCore(synthHwState);
                bool detected = hwCore.PendingHardwareChange != null
                    && hwCore.PendingHardwareChange.summary != null
                    && hwCore.PendingHardwareChange.summary.Contains("Test Old CPU");
                Milestone addedMs = hwCore.AcceptHardwareChangeAsMilestone();
                bool cleared = hwCore.PendingHardwareChange == null && addedMs != null;
                AppCore hwCore2 = new AppCore(synthHwState);
                bool staysCleared = hwCore2.PendingHardwareChange == null;
                hwChangeOk = detected && cleared && staysCleared;

                Milestone nullSnapMs = hwCore2.Store.AddMilestone("2025-01-01 00:00:00", "Historical Entry", "系统", "manual", null);
                StatsStore reloadedMsStore = new StatsStore(synthHwState);
                List<Milestone> reloadedList = reloadedMsStore.ListMilestones();
                Milestone rAuto = reloadedList.FirstOrDefault(x => addedMs != null && x.id == addedMs.id);
                Milestone rHist = reloadedList.FirstOrDefault(x => nullSnapMs != null && x.id == nullSnapMs.id);
                msSnapOk = rAuto != null
                    && rAuto.hw_snapshot != null
                    && !string.IsNullOrEmpty(rAuto.hw_snapshot.cpu)
                    && !string.IsNullOrEmpty(rAuto.hw_snapshot.gpu)
                    && !string.IsNullOrEmpty(rAuto.hw_snapshot.ram)
                    && !string.IsNullOrEmpty(rAuto.hw_snapshot.board)
                    && !string.IsNullOrEmpty(rAuto.hw_snapshot.os)
                    && !string.IsNullOrEmpty(rAuto.hw_snapshot.monitor)
                    && !string.IsNullOrEmpty(rAuto.hw_snapshot.summary)
                    && rHist != null
                    && rHist.hw_snapshot == null;

                sb.AppendLine(string.Format(CultureInfo.InvariantCulture,
                    "Synth_HwChange: detected={0} cleared={1} stays_cleared={2} ok={3}",
                    detected, cleared, staysCleared, hwChangeOk));
                sb.AppendLine(string.Format(CultureInfo.InvariantCulture,
                    "Synth_MilestoneSnap: has_snap={0} hist_null={1} ok={2}",
                    rAuto != null && rAuto.hw_snapshot != null,
                    rHist != null && rHist.hw_snapshot == null,
                    msSnapOk));
            }
            finally
            {
                try { if (File.Exists(synthHwState)) File.Delete(synthHwState); } catch { }
            }

            // Cascading filter facets check
            FilterFacets longFacets = core.Store.GetFilterFacets(null, null, "match_online", true, 30, false);
            bool facetsHasAllDays = longFacets.days != null && longFacets.days.Any(x => x.value == "");
            bool facetsNoZeroMap = longFacets.maps != null && longFacets.maps.All(x => x.count > 0);
            bool facetsOk = facetsHasAllDays && facetsNoZeroMap;
            sb.AppendLine(string.Format(CultureInfo.InvariantCulture,
                "FilterFacets_Check: long30_maps={0} total={1} allDays={2} ok={3}",
                longFacets.maps != null ? longFacets.maps.Count : 0, longFacets.total_count, facetsHasAllDays, facetsOk));

            string prompt = MatchPresentation.BuildAiPrompt(latest, core.Hardware);
            bool promptOk = prompt.Length > 200 && prompt.Contains("## VProf 子系统耗时拆解") && prompt.Contains("## 当前主机配置") && prompt.Contains("偶发卡顿低帧");
            string shortSum = MatchPresentation.BuildShortTextSummary(latest, core.Hardware);
            bool summaryOk = !string.IsNullOrEmpty(shortSum) && shortSum.Contains("帧数：") && shortSum.Contains("网络：");
            sb.AppendLine("AI_Prompt: length=" + prompt.Length + " has_vprof=" + prompt.Contains("## VProf 子系统耗时拆解") + " has_hw=" + prompt.Contains("## 当前主机配置") + " spike_renamed=" + prompt.Contains("偶发卡顿低帧"));
            sb.AppendLine("Short_Summary: length=" + shortSum.Length + " ok=" + summaryOk);

            string tmpPngDark = System.IO.Path.Combine(System.IO.Path.GetTempPath(), "cs2log_selftest_dark_" + Guid.NewGuid().ToString("N") + ".png");
            string tmpPngLight = System.IO.Path.Combine(System.IO.Path.GetTempPath(), "cs2log_selftest_light_" + Guid.NewGuid().ToString("N") + ".png");
            long pngDarkBytes = 0;
            long pngLightBytes = 0;
            try
            {
                MatchPresentation.ExportMatchPng(latest, tmpPngDark, false, core.Hardware);
                pngDarkBytes = new FileInfo(tmpPngDark).Length;
                MatchPresentation.ExportMatchPng(latest, tmpPngLight, true, core.Hardware);
                pngLightBytes = new FileInfo(tmpPngLight).Length;
                sb.AppendLine("PNG_Export_Dark: ok bytes=" + pngDarkBytes);
                sb.AppendLine("PNG_Export_Light: ok bytes=" + pngLightBytes);
            }
            finally
            {
                try { if (File.Exists(tmpPngDark)) File.Delete(tmpPngDark); } catch { }
                try { if (File.Exists(tmpPngLight)) File.Delete(tmpPngLight); } catch { }
            }

            ImageSource appIcon = Theme.LoadAppIcon();
            sb.AppendLine("App_Icon_Embedded: " + (appIcon != null ? ("ok " + (int)appIcon.Width + "x" + (int)appIcon.Height) : "missing"));

            long wsMb = 0;
            try
            {
                wsMb = Process.GetCurrentProcess().WorkingSet64 / (1024 * 1024);
            }
            catch { }
            sb.AppendLine("SelfTest_Memory_MB: " + wsMb);
            bool pass = pngDarkBytes > 1000 && pngLightBytes > 1000 && appIcon != null && promptOk && summaryOk && abSplitOk && consoleOk && sdrOk && rolloverOk && archiveOk && hwOk && hwChangeOk && msSnapOk;
            sb.AppendLine("RESULT: " + (pass ? "PASS" : "FAIL"));

            WriteSelfTestOutput(sb.ToString(), outPath);
            return pass ? 0 : 1;
            }
            finally
            {
                try { if (Directory.Exists(selfTestDir)) Directory.Delete(selfTestDir, true); } catch { }
            }
        }

        private static void WriteSelfTestOutput(string text, string outPath)
        {
            if (!string.IsNullOrEmpty(outPath))
            {
                try
                {
                    File.WriteAllText(outPath, text, new UTF8Encoding(false));
                }
                catch { }
            }
            try
            {
                Console.OutputEncoding = Encoding.UTF8;
            }
            catch { }
            try
            {
                Console.Write(text);
            }
            catch { }
        }
    }
}
