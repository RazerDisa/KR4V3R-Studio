// A real SignalR hub in the place of DonateX for tests/realtime.cpp. POST /act tells it what to do.
using Microsoft.AspNetCore.SignalR;
var builder = WebApplication.CreateBuilder(args);
builder.Logging.ClearProviders();
builder.Services.AddSignalR(o => o.KeepAliveInterval = TimeSpan.FromSeconds(1));
builder.Services.AddCors();
var app = builder.Build();
app.Use(async (ctx, next) =>
{
    if (ctx.Request.Path.StartsWithSegments("/api") && ctx.Request.Headers.Authorization != "Bearer KEY")
    {
        Seen.Refused++;
        ctx.Response.StatusCode = 401;
        return;
    }
    if (ctx.Request.Path.StartsWithSegments("/api") && ctx.Request.Query["affectsOnline"] != "false") Seen.Online++;
    await next();
});
app.MapHub<Donations>("/api/public-donations-hub");
app.MapGet("/seen", () => $"{Seen.Joined} {Seen.Refused} {Seen.Online}");
app.MapPost("/act", async (HttpRequest req, IHubContext<Donations> hub) =>
{
    var what = req.Query["do"].ToString();
    if (what == "drop") { foreach (var c in Seen.Live.Values) c.Abort(); return; }
    var body = await System.Text.Json.JsonSerializer.DeserializeAsync<object>(req.Body);
    await hub.Clients.All.SendAsync(what, body);
});
app.Run();
static class Seen { public static int Joined, Refused, Online; public static System.Collections.Concurrent.ConcurrentDictionary<string, HubCallerContext> Live = new(); }
class Donations : Hub
{
    public override Task OnConnectedAsync() { Seen.Joined++; Seen.Live[Context.ConnectionId] = Context; return Task.CompletedTask; }
    public override Task OnDisconnectedAsync(Exception e) { Seen.Live.TryRemove(Context.ConnectionId, out _); return Task.CompletedTask; }
}
