// connects to the debug server of darmok-lua (--lua-debug-port, luau builds only)
const vscode = require('vscode');
const net = require('net');
const cp = require('child_process');

const processes = new Map();
const output = vscode.window.createOutputChannel('Darmok Luau');

function tryConnect(port) {
    return new Promise((resolve) => {
        const socket = net.connect(port, '127.0.0.1');
        socket.once('connect', () => { socket.destroy(); resolve(true); });
        socket.once('error', () => resolve(false));
    });
}

async function waitForPort(port, child, timeoutMs) {
    const end = Date.now() + timeoutMs;
    while (Date.now() < end) {
        if (child && child.exitCode !== null) {
            throw new Error(`darmok-lua exited with code ${child.exitCode}, see the Darmok Luau output`);
        }
        if (await tryConnect(port)) {
            return;
        }
        await new Promise((r) => setTimeout(r, 100));
    }
    throw new Error(`could not connect to the darmok-lua debug server on port ${port}`);
}

class Factory {
    async createDebugAdapterDescriptor(session) {
        const config = session.configuration;
        const port = config.port || 4711;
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
            await waitForPort(port, child, 20000);
        }
        return new vscode.DebugAdapterServer(port, '127.0.0.1');
    }
}

function activate(context) {
    context.subscriptions.push(
        vscode.debug.registerDebugAdapterDescriptorFactory('darmok-luau', new Factory()),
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
