// browser.mjs -- opens the page in a Chrome of our own, hidden by default, and runs code in it, over the DevTools protocol.
import { spawn } from 'node:child_process';
import { mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { pathToFileURL } from 'node:url';

const CHROME = process.env.CHROME ?? 'C:/Program Files/Google/Chrome/Application/chrome.exe';

/** first: code to run in the page before its own. */
export async function open(file, first = '', flags = ['--headless=new']) {
    const profile = mkdtempSync(join(tmpdir(), 'sota512-'));
    const chrome = spawn(CHROME, ['--remote-debugging-port=0', `--user-data-dir=${profile}`, '--no-first-run', '--enable-gpu', '--window-size=1280,720',
        '--mute-audio', '--autoplay-policy=no-user-gesture-required', ...flags, 'about:blank'], { stdio: ['ignore', 'ignore', 'pipe'] });
    const port = await new Promise((found, failed) => {
        let log = '';
        chrome.stderr.on('data', d => { log += d; const m = log.match(/ws:\/\/[^:]+:(\d+)/); if (m) found(m[1]); });
        chrome.on('exit', () => failed(new Error('Chrome did not start: ' + log)));
    });
    const targets = await (await fetch(`http://127.0.0.1:${port}/json`)).json();
    const socket = new WebSocket(targets.find(t => t.type == 'page').webSocketDebuggerUrl), waiting = new Map(), log = [];
    await new Promise(r => socket.onopen = r);
    let last = 0;
    const send = (method, params = {}) => new Promise(r => { waiting.set(++last, r); socket.send(JSON.stringify({ id: last, method, params })); });
    socket.onmessage = ({ data }) => {
        const m = JSON.parse(data);
        if (m.id) { waiting.get(m.id)(m); waiting.delete(m.id); }
        else if (m.method == 'Runtime.consoleAPICalled') log.push(m.params.args.map(a => a.value ?? a.description).join(' '));
        else if (m.method == 'Runtime.exceptionThrown') log.push(m.params.exceptionDetails.exception?.description ?? m.params.exceptionDetails.text);
        else if (m.method == 'Log.entryAdded') log.push(m.params.entry.text);
    };
    for (const domain of ['Runtime', 'Page', 'Log']) await send(domain + '.enable');
    await send('Page.addScriptToEvaluateOnNewDocument', { source: first });
    await send('Page.navigate', { url: pathToFileURL(file).href });
    const run = async code => {
        const { result, error } = await send('Runtime.evaluate', { expression: code, awaitPromise: true, returnByValue: true, userGesture: true });
        if (error || result.exceptionDetails) throw new Error(error?.message ?? result.exceptionDetails.exception?.description ?? result.exceptionDetails.text);
        return result.result.value;
    };
    const until = async (code, seconds) => {
        for (const end = Date.now() + seconds * 1000; Date.now() < end;) { if (await run(code)) return; await new Promise(r => setTimeout(r, 100)); }
        throw new Error(`waited ${seconds} s for ${code}\n${log.join('\n')}`);
    };
    const close = async () => {
        const gone = new Promise(r => chrome.once('exit', r));
        send('Browser.close');
        await gone;
        for (let i = 0; i < 20; i++) try { rmSync(profile, { recursive: true, force: true }); break; } catch { await new Promise(r => setTimeout(r, 200)); }
    };
    return { run, until, send, close, log };
}

/** One picture of the show, bottom-up RGB like those of the exe's harness. */
export async function still(page, w, h, t) {
    const pixels = await page.run(`(() => {
        if (canvas.width != ${w} || canvas.height != ${h}) { canvas.width = ${w}; canvas.height = ${h}; app.demo_resize(demo, ${w}, ${h}); }
        app.demo_still(demo, ${t}, ${w});
        const p = new Uint8Array(${w * h * 4}); gl.readPixels(0, 0, ${w}, ${h}, gl.RGBA, gl.UNSIGNED_BYTE, p);
        let s = ''; for (let i = 0; i < p.length; i += 32768) s += String.fromCharCode(...p.subarray(i, i + 32768));
        return btoa(s);
    })()`);
    const rgba = Buffer.from(pixels, 'base64'), rgb = Buffer.alloc(w * h * 3);
    for (let i = 0, k = 0; i < rgba.length; i++) if (i % 4 != 3) rgb[k++] = rgba[i];
    return rgb;
}
