// connects to the debug server of darmok-lua (--lua-debug-port)
const vscode = require('vscode');
const net = require('net');
const cp = require('child_process');

const processes = new Map();
const output = vscode.window.createOutputChannel('Darmok Lua');

function tryConnect(host, port) {
    return new Promise((resolve) => {
        const socket = net.connect(port, host);
        socket.once('connect', () => { socket.destroy(); resolve(true); });
        socket.once('error', () => resolve(false));
    });
}

async function waitForPort(host, port, child, timeoutMs) {
    const end = Date.now() + timeoutMs;
    while (Date.now() < end) {
        if (child && child.exitCode !== null) {
            throw new Error(`darmok-lua exited with code ${child.exitCode}, see the Darmok Lua output`);
        }
        if (await tryConnect(host, port)) {
            return;
        }
        await new Promise((r) => setTimeout(r, 100));
    }
    throw new Error(`could not connect to the darmok-lua debug server on ${host}:${port}`);
}

class Factory {
    async createDebugAdapterDescriptor(session) {
        const config = session.configuration;
        const port = config.port || 4711;
        // launched programs always run locally
        const host = config.request === 'launch' ? '127.0.0.1' : (config.host || '127.0.0.1');
        if (config.request === 'launch') {
            const args = [];
            if (config.main) {
                args.push('-m', config.main);
            }
            args.push('--lua-debug-port', String(port), '--lua-debug-wait', ...(config.args || []));
            const child = cp.spawn(config.program, args, { cwd: config.cwd || undefined });
            child.stdout.on('data', (d) => output.append(d.toString()));
            child.stderr.on('data', (d) => output.append(d.toString()));
            processes.set(session.id, child);
            output.show(true);
            await waitForPort(host, port, child, 20000);
        }
        return new vscode.DebugAdapterServer(port, host);
    }
}

function activate(context) {
    context.subscriptions.push(
        vscode.debug.registerDebugAdapterDescriptorFactory('darmok-lua', new Factory()),
        vscode.debug.onDidTerminateDebugSession((session) => {
            const child = processes.get(session.id);
            if (child) {
                child.kill();
                processes.delete(session.id);
            }
        }),
    );
}

function deactivate() {
    for (const child of processes.values()) {
        child.kill();
    }
}

module.exports = { activate, deactivate };
