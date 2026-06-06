const Watcher = require('./lib/binding');

const watchers = [
  new Watcher({
    processName: 'StardewModdingAPI.exe',
    title: 'Stardew Valley',
    intervalMs: 1000,
  }),
  new Watcher({
    processName: 'dotnet.exe',
    title: 'Terraria',
    intervalMs: 1000,
  }),
];

for (const watcher of watchers) {
  watcher.start((event) => {
    console.log(`[${event.type}] pid=${event.pid} process=${event.processName} hwnd=${event.hwnd}`);
  });
}

console.log('Watching Stardew and Terraria. Press Ctrl+C to stop.');

function stopWatchers() {
  for (const watcher of watchers) {
    watcher.stop();
  }
}

process.on('SIGINT', () => {
  stopWatchers();
  process.exit(0);
});

process.on('exit', stopWatchers);
