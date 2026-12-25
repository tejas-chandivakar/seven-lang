import * as path from 'path';
import * as fs from 'fs';
import { workspace, ExtensionContext, window } from 'vscode';
import {
    LanguageClient,
    LanguageClientOptions,
    ServerOptions,
    TransportKind
} from 'vscode-languageclient/node';

let client: LanguageClient | undefined;

function findLspExecutable(): string | undefined {
    const config = workspace.getConfiguration('seven');
    const configPath = config.get<string>('lspPath');
    if (configPath && fs.existsSync(configPath)) return configPath;

    const candidates = [
        'seven-lsp',
        'seven-lsp.exe',
        path.join('build', 'seven-lsp.exe'),
        path.join('build', 'seven-lsp'),
    ];

    for (const ws of workspace.workspaceFolders || []) {
        for (const c of candidates) {
            const full = path.join(ws.uri.fsPath, c);
            if (fs.existsSync(full)) return full;
        }
    }

    // Check PATH
    const pathDirs = (process.env.PATH || '').split(path.delimiter);
    const exeName = process.platform === 'win32' ? 'seven-lsp.exe' : 'seven-lsp';
    for (const dir of pathDirs) {
        const full = path.join(dir, exeName);
        if (fs.existsSync(full)) return full;
    }

    return undefined;
}

export function activate(context: ExtensionContext): void {
    const serverPath = findLspExecutable();
    if (!serverPath) {
        window.showWarningMessage(
            'SEVEN LSP server not found. Set seven.lspPath in settings or place seven-lsp in your PATH.'
        );
        return;
    }

    const serverOptions: ServerOptions = {
        run:   { command: serverPath, transport: TransportKind.stdio },
        debug: { command: serverPath, transport: TransportKind.stdio }
    };

    const clientOptions: LanguageClientOptions = {
        documentSelector: [{ scheme: 'file', language: 'seven' }],
        synchronize: {
            fileEvents: workspace.createFileSystemWatcher('**/*.{seven,sev,sv7,s7}')
        }
    };

    client = new LanguageClient(
        'sevenLanguageServer',
        'SEVEN Language Server',
        serverOptions,
        clientOptions
    );

    client.start();
}

export function deactivate(): Thenable<void> | undefined {
    return client?.stop();
}
