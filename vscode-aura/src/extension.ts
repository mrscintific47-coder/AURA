// ============================================================
//  vscode-aura/src/extension.ts
//
//  AURA VS Code Extension — Phase 9
//
//  Activates on .phx files, runs `aura check --json <file>`
//  on every save, and surfaces all diagnostics (errors +
//  warnings) in VS Code's Problems panel.
//
//  Configuration:
//    aura.executablePath  — path to the aura binary (default: "aura")
//    aura.enableLinting   — toggle linting on save (default: true)
// ============================================================

import * as vscode from 'vscode';
import * as cp from 'child_process';
import * as path from 'path';

// ── Diagnostic collection (one per extension lifetime) ───────
let diagnosticCollection: vscode.DiagnosticCollection;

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

    const auraPath = config.get<string>('executablePath', 'aura');
    const filePath = doc.fileName;

    // Run: aura check --json <file>
    const cmd = `"${auraPath}" check --json "${filePath}"`;
    cp.exec(cmd, { cwd: path.dirname(filePath) }, (err, stdout, stderr) => {
        // aura exits 1 when there are errors — that is expected.
        // stderr is ignored; diagnostics come from stdout JSON.
        const output = stdout.trim();
        if (!output) {
            diagnosticCollection.set(doc.uri, []);
            return;
        }

        let items: AuraDiagnostic[];
        try {
            items = JSON.parse(output) as AuraDiagnostic[];
        } catch {
            // Not valid JSON — aura binary may be missing or crashed
            const msg = `AURA: failed to parse output. Is '${auraPath}' installed? stderr: ${stderr}`;
            vscode.window.showErrorMessage(msg);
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
