const Watcher = require('./lib/binding');

// Inicializa una única instancia de Watcher con la lista de objetivos (targets) a monitorear.
const watcher = new Watcher({
  intervalMs: 1000,
  targets: [
    {
      videogameId: 1,
      processName: 'StardewModdingAPI.exe',
      title: 'Stardew Valley',
    },
    {
      videogameId: 2,
      processName: 'dotnet.exe',
      title: 'Terraria',
    },
  ],
});

// Inicia el proceso de monitoreo en segundo plano.
// El callback recibe eventos cuando uno de los procesos objetivo se inicia o detiene.
watcher.start((event) => {
  console.log(`[${event.type}] videogame=${event.videogameId} pid=${event.pid} process=${event.processName} hwnd=${event.hwnd}`);
});

console.log('Watching Stardew and Terraria. Press Ctrl+C to stop.');

// Detiene el monitoreo liberando los recursos y deteniendo el hilo de ejecución secundario.
function stopWatchers() {
  watcher.stop();
}

// Escucha señales de interrupción (como Ctrl+C) para apagar el watcher de forma limpia antes de salir.
process.on('SIGINT', () => {
  stopWatchers();
  process.exit(0);
});

process.on('exit', stopWatchers);
