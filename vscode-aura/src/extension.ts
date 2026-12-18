// ============================================================
//  vscode-aura/src/extension.ts
//
//  AURA VS Code Extension — Phase 9
//
//  Activates on .phx files, runs `aura check --json <file>`
//  on every save, and surfaces all diagnostics (errors +
//  warnings) in VS Code's Problems panel.
//
//  Binary resolution order (no config needed):
//    1. aura.executablePath setting (if explicitly set)
//    2. <workspace>/build/aura   (default build output)
//    3. "aura" on the system PATH
// ============================================================

import * as vscode from 'vscode';
import * as cp from 'child_process';
import * as fs from 'fs';
import * as path from 'path';

// ── Diagnostic collection (one per extension lifetime) ───────
let diagnosticCollection: vscode.DiagnosticCollection;

// ── resolveAuraBinary ─────────────────────────────────────────
// Returns the best available path to the aura binary.
// No settings.json required for the common case.
function resolveAuraBinary(): string {
    const config = vscode.workspace.getConfiguration('aura');
    const explicit = config.get<string>('executablePath', '').trim();

    // 1. If the user explicitly set a non-default value, honour it.
    if (explicit && explicit !== 'aura') {
        return explicit;
    }

    // 2. ~/.local/bin/aura  (installed by: cp build/aura ~/.local/bin/aura)
    const localBin = path.join(process.env['HOME'] ?? '', '.local', 'bin', 'aura');
    if (fs.existsSync(localBin)) {
        return localBin;
    }

    // 3. <workspaceFolder>/build/aura  (fallback when running from source).
    const folders = vscode.workspace.workspaceFolders;
    if (folders && folders.length > 0) {
        const candidate = path.join(folders[0].uri.fsPath, 'build', 'aura');
        if (fs.existsSync(candidate)) {
            return candidate;
        }
    }

    // 4. "aura" on the system PATH.
    return 'aura';
}

// ── Activate ─────────────────────────────────────────────────
export function activate(context: vscode.ExtensionContext): void {
    diagnosticCollection = vscode.languages.createDiagnosticCollection('aura');
    context.subscriptions.push(diagnosticCollection);

    // Lint on save
    context.subscriptions.push(
        vscode.workspace.onDidSaveTextDocument((doc) => {
            if (doc.languageId === 'physix') {
                lintDocument(doc);
            }
        })
    );

    // Lint on open
    context.subscriptions.push(
        vscode.workspace.onDidOpenTextDocument((doc) => {
            if (doc.languageId === 'physix') {
                lintDocument(doc);
            }
        })
    );

    // Lint all already-open .phx documents at activation time
    vscode.workspace.textDocuments.forEach((doc) => {
        if (doc.languageId === 'physix') {
            lintDocument(doc);
        }
    });

    // Clear diagnostics when a document is closed
    context.subscriptions.push(
        vscode.workspace.onDidCloseTextDocument((doc) => {
            diagnosticCollection.delete(doc.uri);
        })
    );
}

// ── Deactivate ───────────────────────────────────────────────
export function deactivate(): void {
    diagnosticCollection.clear();
    diagnosticCollection.dispose();
}

// ── lintDocument ─────────────────────────────────────────────
function lintDocument(doc: vscode.TextDocument): void {
    const config = vscode.workspace.getConfiguration('aura');
    if (!config.get<boolean>('enableLinting', true)) {
        diagnosticCollection.delete(doc.uri);
        return;
    }

    const auraPath = resolveAuraBinary();
    const filePath = doc.fileName;

    // Run: aura check --json <file>
    const cmd = `"${auraPath}" check --json "${filePath}"`;
    cp.exec(cmd, { cwd: path.dirname(filePath) }, (err, stdout, stderr) => {
        // aura exits 1 (errors) or 2 (warnings) — both are expected.
        // Diagnostics come from stdout JSON; stderr is ignored.
        const output = stdout.trim();
        if (!output) {
            diagnosticCollection.set(doc.uri, []);
            return;
        }

        let items: AuraDiagnostic[];
        try {
            items = JSON.parse(output) as AuraDiagnostic[];
        } catch {
            // Not valid JSON — aura binary may be missing or crashed.
            vscode.window.showErrorMessage(
                `AURA: could not parse output from '${auraPath}'. ` +
                `Make sure the project is built: cmake --build build`
            );
            return;
        }

        const diagnostics = items.map(toDiagnostic);
        diagnosticCollection.set(doc.uri, diagnostics);
    });
}

// ── JSON diagnostic shape emitted by `aura check --json` ─────
interface AuraDiagnostic {
    file:    string;
    line:    number;   // 1-based
    col:     number;   // 1-based
    code:    string;   // e.g. "AURA-W-DIVZERO"
    message: string;
}

// ── Map an AuraDiagnostic to a vscode.Diagnostic ─────────────
function toDiagnostic(d: AuraDiagnostic): vscode.Diagnostic {
    // VS Code positions are 0-based; AURA outputs 1-based
    const line = Math.max(0, d.line - 1);
    const col  = Math.max(0, d.col  - 1);
    const range = new vscode.Range(line, col, line, col + 1);

    const severity = d.code.startsWith('AURA-E')
        ? vscode.DiagnosticSeverity.Error
        : vscode.DiagnosticSeverity.Warning;

    const diag = new vscode.Diagnostic(range, `${d.code}: ${d.message}`, severity);
    diag.source = 'aura';
    diag.code   = d.code;
    return diag;
}
