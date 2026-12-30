// Minimal diagnostics-only LSP client for the Helio language server.
// This TypeScript source compiles to extension.js via `npm run build`.
// It only launches the server, forwards document state, and renders diagnostics.

declare function require(name: string): any;
declare const module: { exports: any };
declare const process: { pid: number };
declare const Buffer: any;
declare const console: { error(...args: any[]): void };
declare function setTimeout(callback: () => void, milliseconds: number): any;
declare function clearTimeout(handle: any): void;

const cp: any = require('child_process');
const fs: any = require('fs');
const path: any = require('path');
const vscode: any = require('vscode');

interface PendingRequest {
    resolve: (value?: any) => void;
    reject: (error: any) => void;
}

let client: HelioLanguageClient | null = null;

function isHelioDocument(document: any): boolean {
    return document && (document.languageId === 'helio' || document.uri.fsPath.endsWith('.hlo'));
}

function resolveServerPath(): string {
    const configured = vscode.workspace.getConfiguration('helio').get('languageServer.path', '');
    if (configured && configured.trim()) return configured.trim();
    const folders = vscode.workspace.workspaceFolders || [];
    for (const folder of folders) {
        const candidate = path.join(folder.uri.fsPath, 'helio');
        try {
            if (fs.existsSync(candidate) && fs.statSync(candidate).isFile()) return candidate;
        } catch (_) {
            // Keep looking for a local build.
        }
    }
    return 'helio';
}

class HelioLanguageClient {
    private context: any;
    private nextId: number;
    private pending: Map<number, PendingRequest>;
    private buffer: any;
    private initialized: boolean;
    private stopping: boolean;
    private diagnostics: any;
    private status: any;
    private process: any = null;

    constructor(context: any) {
        this.context = context;
        this.nextId = 1;
        this.pending = new Map<number, PendingRequest>();
        this.buffer = Buffer.alloc(0);
        this.initialized = false;
        this.stopping = false;
        this.diagnostics = vscode.languages.createDiagnosticCollection('helio');
        this.status = vscode.window.createStatusBarItem(vscode.StatusBarAlignment.Left, 20);
        this.status.name = 'Helio';
        this.status.text = 'Helio: starting';
        this.status.show();
        context.subscriptions.push(this.diagnostics, this.status);
    }

    start(): void {
        const serverPath = resolveServerPath();
        this.status.text = 'Helio: starting';
        this.process = cp.spawn(serverPath, ['lsp'], { stdio: ['pipe', 'pipe', 'pipe'] });
        this.process.on('error', (error: any) => {
            this.status.text = 'Helio: server failed';
            if (!this.stopping) {
                vscode.window.showErrorMessage(
                    'Helio language server failed to start (' + serverPath + '): ' + error.message +
                    '. Build with `make` or set `helio.languageServer.path`.');
            }
        });
        this.process.on('exit', (code: any, signal: any) => {
            this.status.text = 'Helio: stopped';
            if (!this.stopping && !this.initialized) {
                vscode.window.showErrorMessage(
                    'Helio language server exited during startup (' + (signal || code) + ').');
            } else if (!this.stopping) {
                vscode.window.showWarningMessage('Helio language server stopped unexpectedly.');
            }
            this.failPending(new Error('Helio language server exited'));
        });
        this.process.stderr.on('data', (chunk: any) => {
            console.error('[helio lsp] ' + chunk.toString());
        });
        this.process.stdout.on('data', (chunk: any) => this.onData(chunk));
        this.request('initialize', {
            processId: process.pid,
            rootUri: vscode.workspace.workspaceFolders && vscode.workspace.workspaceFolders.length
                ? vscode.workspace.workspaceFolders[0].uri.toString() : null,
            workspaceFolders: (vscode.workspace.workspaceFolders || []).map((folder: any) => ({
                uri: folder.uri.toString(),
                name: folder.name,
            })),
            capabilities: {
                general: { positionEncodings: ['utf-16'] },
                textDocument: {
                    synchronization: { didSave: true },
                    publishDiagnostics: { versionSupport: true },
                },
            },
        }).then((result: any) => {
            if (!result) return;
            this.initialized = true;
            this.status.text = 'Helio: ready';
            this.notify('initialized', {});
            for (const document of vscode.workspace.textDocuments) {
                if (isHelioDocument(document)) this.didOpen(document);
            }
        }).catch((error: any) => {
            this.status.text = 'Helio: startup failed';
            vscode.window.showErrorMessage('Helio language server initialization failed: ' + error.message);
        });
    }

    send(message: any, target?: any): void {
        const child = target || this.process;
        if (!child || !child.stdin || child.stdin.destroyed) return;
        const body = Buffer.from(JSON.stringify(message), 'utf8');
        child.stdin.write('Content-Length: ' + body.length + '\r\n\r\n');
        child.stdin.write(body);
    }

    request(method: string, params?: any): Promise<any> {
        const id = this.nextId++;
        return new Promise<any>((resolve, reject) => {
            this.pending.set(id, { resolve, reject });
            this.send({ jsonrpc: '2.0', id, method, params });
        });
    }

    notify(method: string, params?: any): void {
        this.send({ jsonrpc: '2.0', method, params });
    }

    failPending(error: Error): void {
        for (const pending of this.pending.values()) pending.reject(error);
        this.pending.clear();
    }

    onData(chunk: any): void {
        this.buffer = Buffer.concat([this.buffer, chunk]);
        for (;;) {
            const separator: number = this.buffer.indexOf('\r\n\r\n');
            if (separator < 0) return;
            const header: string = this.buffer.slice(0, separator).toString('ascii');
            const match = /(?:^|\r\n)Content-Length:\s*(\d+)/i.exec(header);
            if (!match) {
                this.buffer = this.buffer.slice(separator + 4);
                continue;
            }
            const length = Number(match[1]);
            const start = separator + 4;
            if (this.buffer.length < start + length) return;
            const body: string = this.buffer.slice(start, start + length).toString('utf8');
            this.buffer = this.buffer.slice(start + length);
            let message: any;
            try {
                message = JSON.parse(body);
            } catch (_) {
                continue;
            }
            this.handleMessage(message);
        }
    }

    handleMessage(message: any): void {
        if (Object.prototype.hasOwnProperty.call(message, 'id') && this.pending.has(message.id)) {
            const pending = this.pending.get(message.id)!;
            this.pending.delete(message.id);
            if (message.error) pending.reject(new Error(message.error.message || 'LSP error'));
            else pending.resolve(message.result);
            return;
        }
        if (message.method === 'textDocument/publishDiagnostics' && message.params) {
            this.publish(message.params);
        }
    }

    publish(params: any): void {
        const uri = vscode.Uri.parse(params.uri);
        if (!Array.isArray(params.diagnostics) || params.diagnostics.length === 0) {
            this.diagnostics.delete(uri);
            return;
        }
        const diagnostics = params.diagnostics.map((item: any) => {
            const range = new vscode.Range(
                item.range.start.line, item.range.start.character,
                item.range.end.line, item.range.end.character);
            const diagnostic = new vscode.Diagnostic(
                range, item.message, vscode.DiagnosticSeverity.Error);
            diagnostic.source = item.source || 'helio';
            return diagnostic;
        });
        this.diagnostics.set(uri, diagnostics);
    }

    didOpen(document: any): void {
        if (!this.initialized) return;
        this.notify('textDocument/didOpen', {
            textDocument: {
                uri: document.uri.toString(),
                languageId: 'helio',
                version: document.version,
                text: document.getText(),
            },
        });
    }

    didChange(document: any): void {
        if (!this.initialized) return;
        this.notify('textDocument/didChange', {
            textDocument: { uri: document.uri.toString(), version: document.version },
            contentChanges: [{ text: document.getText() }],
        });
    }

    didSave(document: any): void {
        if (!this.initialized) return;
        this.notify('textDocument/didSave', {
            textDocument: { uri: document.uri.toString() },
        });
    }

    didClose(document: any): void {
        if (!this.initialized) return;
        this.notify('textDocument/didClose', {
            textDocument: { uri: document.uri.toString() },
        });
        this.diagnostics.delete(document.uri);
    }

    stop(): Promise<void> {
        this.stopping = true;
        if (!this.process) return Promise.resolve();
        const child = this.process;
        const exited = new Promise<void>((resolve) => child.once('exit', resolve));
        let shutdown: Promise<void> = Promise.resolve();
        if (this.initialized) {
            shutdown = new Promise<void>((resolve) => {
                const id = this.nextId++;
                const timer = setTimeout(() => resolve(), 500);
                this.pending.set(id, {
                    resolve: () => { clearTimeout(timer); resolve(); },
                    reject: () => { clearTimeout(timer); resolve(); },
                });
                this.send({ jsonrpc: '2.0', id, method: 'shutdown', params: null }, child);
            });
        }
        return shutdown.then(() => {
            this.send({ jsonrpc: '2.0', method: 'exit' }, child);
            const timer = setTimeout(() => child.kill(), 500);
            return exited.then(() => {
                clearTimeout(timer);
                if (this.process === child) this.process = null;
            });
        });
    }
}

function activate(context: any): void {
    const active = new HelioLanguageClient(context);
    client = active;
    active.start();
    context.subscriptions.push(
        vscode.workspace.onDidOpenTextDocument((document: any) => {
            if (isHelioDocument(document)) active.didOpen(document);
        }),
        vscode.workspace.onDidChangeTextDocument((event: any) => {
            if (isHelioDocument(event.document) && event.contentChanges.length > 0) {
                active.didChange(event.document);
            }
        }),
        vscode.workspace.onDidSaveTextDocument((document: any) => {
            if (isHelioDocument(document)) active.didSave(document);
        }),
        vscode.workspace.onDidCloseTextDocument((document: any) => {
            if (isHelioDocument(document)) active.didClose(document);
        })
    );
}

function deactivate(): Promise<void> {
    if (!client) return Promise.resolve();
    const active = client;
    client = null;
    return active.stop();
}

module.exports = { activate, deactivate };
