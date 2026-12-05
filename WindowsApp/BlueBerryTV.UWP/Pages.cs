using System;
using System.Collections.Generic;
using System.Net.Http;
using System.Threading.Tasks;
using Windows.Data.Json;
using Windows.UI;
using Windows.UI.Xaml;
using Windows.UI.Xaml.Controls;
using Windows.UI.Xaml.Input;
using Windows.UI.Xaml.Media;
using Windows.UI.Xaml.Media.Imaging;
using Windows.UI.Xaml.Navigation;

namespace BlueBerryTV
{
    static class UI
    {
        public static readonly Brush Bg = new SolidColorBrush(Color.FromArgb(255, 11, 16, 32));
        public static readonly Brush Dim = new SolidColorBrush(Color.FromArgb(255, 150, 160, 180));
        public static TextBlock Text(string s, double size = 14, bool bold = false, Brush fg = null)
        { return new TextBlock { Text = s, FontSize = size, FontWeight = bold ? Windows.UI.Text.FontWeights.SemiBold : Windows.UI.Text.FontWeights.Normal, TextWrapping = TextWrapping.Wrap, Foreground = fg }; }

        /// One horizontal rail of posters.
        public static FrameworkElement Rail(string title, List<Item> items, Frame nav, bool landscape)
        {
            var box = new StackPanel { Margin = new Thickness(0, 8, 0, 8) };
            box.Children.Add(new TextBlock { Text = title, FontSize = 18, FontWeight = Windows.UI.Text.FontWeights.SemiBold, Margin = new Thickness(12, 0, 12, 6) });
            var row = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(8, 0, 8, 0) };
            double w = landscape ? 210 : 120, h = landscape ? 118 : 180;
            foreach (var it in items)
            {
                var path = landscape && !string.IsNullOrEmpty(it.Back) ? it.Back : it.Poster;
                if (string.IsNullOrEmpty(path)) continue;
                var img = new Image { Width = w, Height = h, Stretch = Stretch.UniformToFill, Source = new BitmapImage(new Uri(Net.Img(path, landscape ? "w300" : "w185"))) };
                var cap = Text(it.Title, 12, false, Dim); cap.MaxLines = 1; cap.TextTrimming = TextTrimming.CharacterEllipsis; cap.Width = w;
                var sp = new StackPanel(); sp.Children.Add(img); sp.Children.Add(cap);
                var b = new Button { Content = sp, Padding = new Thickness(0), Margin = new Thickness(4), Background = null, Tag = it };
                b.Click += (s, e) => nav.Navigate(typeof(DetailPage), (Item)((Button)s).Tag);
                row.Children.Add(b);
            }
            box.Children.Add(new ScrollViewer { HorizontalScrollBarVisibility = ScrollBarVisibility.Hidden, VerticalScrollMode = ScrollMode.Disabled, HorizontalScrollMode = ScrollMode.Enabled, Content = row });
            return box;
        }
    }

    public sealed class SignInPage : Page
    {
        TextBox email = new TextBox { PlaceholderText = "Email", InputScope = new InputScope { Names = { new InputScopeName(InputScopeNameValue.EmailSmtpAddress) } } };
        PasswordBox pass = new PasswordBox { PlaceholderText = "Password" };
        TextBlock err = UI.Text("", 13, false, new SolidColorBrush(Colors.Salmon));
        Button go = new Button { Content = "Sign in", HorizontalAlignment = HorizontalAlignment.Stretch, Margin = new Thickness(0, 12, 0, 0) };
        public SignInPage()
        {
            Background = UI.Bg;
            var p = new StackPanel { VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(24), MaxWidth = 420 };
            p.Children.Add(UI.Text("BlueBerry TV", 32, true));
            p.Children.Add(UI.Text("Sign in with your BlueBerry ID. Create an account in the iOS app or BlueBerry Music first.", 13, false, UI.Dim));
            email.Margin = new Thickness(0, 16, 0, 8); pass.Margin = new Thickness(0, 0, 0, 0);
            p.Children.Add(email); p.Children.Add(pass); p.Children.Add(err); p.Children.Add(go);
            Content = p;
            go.Click += async (s, e) =>
            {
                go.IsEnabled = false; err.Text = "";
                try { await Auth.SignIn(email.Text.Trim(), pass.Password); Frame.Navigate(typeof(MainPage)); Frame.BackStack.Clear(); }
                catch (Exception ex) { err.Text = ex.Message; }
                go.IsEnabled = true;
            };
        }
    }

    public sealed class MainPage : Page
    {
        StackPanel home = new StackPanel(), movies = new StackPanel(), tv = new StackPanel(), lib = new StackPanel(), results = new StackPanel();
        bool loaded;
        public MainPage()
        {
            Background = UI.Bg;
            var pivot = new Pivot { Title = "BlueBerry TV" };
            Func<string, StackPanel, PivotItem> tab = (h, p) => new PivotItem { Header = h, Content = new ScrollViewer { Content = p } };
            pivot.Items.Add(tab("home", home)); pivot.Items.Add(tab("movies", movies)); pivot.Items.Add(tab("tv", tv));
            var search = new TextBox { PlaceholderText = "Search movies & shows", Margin = new Thickness(12, 0, 12, 8) };
            search.KeyDown += async (s, e) => { if (e.Key == Windows.System.VirtualKey.Enter && search.Text.Trim() != "") { results.Children.Clear(); results.Children.Add(UI.Rail("Results", await Net.Titles("/search/multi", null, "query=" + Uri.EscapeDataString(search.Text.Trim())), Frame, false)); } };
            var sp = new StackPanel(); sp.Children.Add(search); sp.Children.Add(results);
            pivot.Items.Add(new PivotItem { Header = "search", Content = new ScrollViewer { Content = sp } });
            pivot.Items.Add(tab("library", lib));
            pivot.SelectionChanged += (s, e) => { if (pivot.SelectedIndex == 4) ShowLibrary(); };
            var so = new Button { Content = "Sign out", Margin = new Thickness(12) };
            so.Click += (s, e) => { Auth.SignOut(); Frame.Navigate(typeof(SignInPage)); Frame.BackStack.Clear(); };
            lib.Children.Add(so);
            Content = pivot;
        }
        void ShowLibrary()
        {
            while (lib.Children.Count > 1) lib.Children.RemoveAt(1);
            var l = Watchlist.All();
            lib.Children.Add(l.Count == 0 ? UI.Text("Your list is empty. Open a title and tap + My List.", 14, false, UI.Dim) : UI.Rail("My List", l, Frame, false));
        }
        protected override async void OnNavigatedTo(NavigationEventArgs e)
        {
            if (!Auth.SignedIn) { Frame.Navigate(typeof(SignInPage)); return; }
            if (loaded) return; loaded = true;
            try
            {
                await Fill(home, new[] { new[] { "Trending this week", "/trending/all/week", "", "L" }, new[] { "Popular movies", "/movie/popular", "movie", "P" }, new[] { "Popular shows", "/tv/popular", "tv", "L" }, new[] { "Top rated movies", "/movie/top_rated", "movie", "P" }, new[] { "Top rated shows", "/tv/top_rated", "tv", "L" } });
                await Fill(movies, new[] { new[] { "Now playing", "/movie/now_playing", "movie", "L" }, new[] { "Popular", "/movie/popular", "movie", "P" }, new[] { "Top rated", "/movie/top_rated", "movie", "P" }, new[] { "Coming soon", "/movie/upcoming", "movie", "L" } });
                await Fill(tv, new[] { new[] { "On the air", "/tv/on_the_air", "tv", "L" }, new[] { "Popular", "/tv/popular", "tv", "P" }, new[] { "Top rated", "/tv/top_rated", "tv", "P" }, new[] { "Airing today", "/tv/airing_today", "tv", "L" } });
            }
            catch (Exception ex) { loaded = false; home.Children.Add(UI.Text("Couldn't load: " + ex.Message, 14, false, UI.Dim)); }
        }
        async Task Fill(StackPanel host, string[][] rows)
        {
            foreach (var r in rows) host.Children.Add(UI.Rail(r[0], await Net.Titles(r[1], r[2] == "" ? null : r[2]), Frame, r[3] == "L"));
        }
    }

    class PlayArgs { public string Type; public int Id; public int? Season, Episode; }

    public sealed class DetailPage : Page
    {
        Item item; ComboBox seasonBox = new ComboBox { Header = "Season", Margin = new Thickness(0, 8, 0, 0), HorizontalAlignment = HorizontalAlignment.Stretch };
        ComboBox epBox = new ComboBox { Header = "Episode", Margin = new Thickness(0, 8, 0, 0), HorizontalAlignment = HorizontalAlignment.Stretch };
        Dictionary<int, int> counts = new Dictionary<int, int>();
        protected override async void OnNavigatedTo(NavigationEventArgs e)
        {
            item = (Item)e.Parameter; Background = UI.Bg;
            var p = new StackPanel { Margin = new Thickness(16) };
            if (!string.IsNullOrEmpty(item.Back)) p.Children.Add(new Image { Source = new BitmapImage(new Uri(Net.Img(item.Back, "w780"))), Stretch = Stretch.UniformToFill, MaxHeight = 200 });
            p.Children.Add(UI.Text(item.Title, 26, true)); p.Children.Add(UI.Text(item.Year, 13, false, UI.Dim));
            var watch = new Button { Content = item.Type == "tv" ? "Watch" : "Watch Movie", HorizontalAlignment = HorizontalAlignment.Stretch, Margin = new Thickness(0, 12, 0, 0) };
            var list = new Button { HorizontalAlignment = HorizontalAlignment.Stretch, Margin = new Thickness(0, 8, 0, 0) };
            Action upd = () => list.Content = Watchlist.Has(item.Id, item.Type) ? "✓ In My List" : "+ My List";
            upd(); list.Click += (s, a) => { Watchlist.Toggle(item); upd(); };
            p.Children.Add(watch); p.Children.Add(list);
            if (item.Type == "tv") { p.Children.Add(seasonBox); p.Children.Add(epBox); }
            p.Children.Add(UI.Text(item.Overview, 14, false, UI.Dim)); p.Children[p.Children.Count - 1].SetValue(MarginProperty, new Thickness(0, 12, 0, 0));
            Content = new ScrollViewer { Content = p };
            watch.Click += (s, a) =>
            {
                var args = new PlayArgs { Type = item.Type, Id = item.Id };
                if (item.Type == "tv" && seasonBox.SelectedItem != null) { args.Season = (int)((ComboBoxItem)seasonBox.SelectedItem).Tag; args.Episode = epBox.SelectedIndex + 1; }
                Frame.Navigate(typeof(PlayerPage), args);
            };
            if (item.Type != "tv") return;
            try
            {
                foreach (var v in J.A(await Net.Tmdb("/tv/" + item.Id), "seasons")) { var o = v.GetObject(); int n = J.I(o, "season_number"); if (n < 1) continue; counts[n] = J.I(o, "episode_count"); seasonBox.Items.Add(new ComboBoxItem { Content = "Season " + n, Tag = n }); }
                seasonBox.SelectionChanged += (s, a) => { epBox.Items.Clear(); if (seasonBox.SelectedItem == null) return; int c = counts[(int)((ComboBoxItem)seasonBox.SelectedItem).Tag]; for (int i = 1; i <= c; i++) epBox.Items.Add("Episode " + i); epBox.SelectedIndex = 0; };
                seasonBox.SelectedIndex = 0;
            }
            catch { }
        }
    }

    public sealed class PlayerPage : Page
    {
        WebView web = new WebView { DefaultBackgroundColor = Colors.Black }; TextBlock msg = UI.Text("Loading player…", 14, false, UI.Dim);
        protected override async void OnNavigatedTo(NavigationEventArgs e)
        {
            var a = (PlayArgs)e.Parameter; Background = new SolidColorBrush(Colors.Black);
            var g = new Grid(); g.Children.Add(web); g.Children.Add(msg); msg.HorizontalAlignment = HorizontalAlignment.Center; msg.VerticalAlignment = VerticalAlignment.Center; Content = g;
            web.NavigationCompleted += (s, x) => msg.Visibility = Visibility.Collapsed;
            web.ContainsFullScreenElementChanged += (s, x) => Windows.UI.ViewManagement.ApplicationView.GetForCurrentView().TryEnterFullScreenMode();
            try
            {
                var url = await Net.TrailerUrl(a.Type, a.Id, a.Season, a.Episode);
                if (url == null) { msg.Text = "No stream found for this title."; return; }
                var req = new Windows.Web.Http.HttpRequestMessage(Windows.Web.Http.HttpMethod.Get, new Uri(url)); req.Headers.Referer = new Uri(Config.EmbedOrigin);
                web.NavigateWithHttpRequestMessage(req);   // the provider's own player page, referrer set like on iOS
            }
            catch (Exception ex) { msg.Text = "Couldn't start playback: " + ex.Message; }
        }
        protected override void OnNavigatedFrom(NavigationEventArgs e) { web.NavigateToString(""); Windows.UI.ViewManagement.ApplicationView.GetForCurrentView().ExitFullScreenMode(); }
    }
}
