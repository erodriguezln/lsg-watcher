# watcher

Native Node.js addon and C++ CLI for watching Windows processes by executable name and optional window title.

## Build `.node` Addon

```powershell
npm install
```

Outputs:

```text
build/Release/watcher-native.node
```

Example:

```javascript
const Watcher = require('./lib/binding');

const watcher = new Watcher({
  processName: 'dotnet.exe',
  title: 'Terraria',
  intervalMs: 1000,
});

watcher.start((event) => {
  console.log(event);
});
```

## CLI

```powershell
cmake --build "cmake-build-debug"
```

Run:

```powershell
./cmake-build-debug/watcher.exe
```

## Test With `main.js`

Build the `.node` addon first:

```powershell
npm install
```

Then run:

```powershell
node --napi-modules main.js
```
