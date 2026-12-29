// KISpec tests for the web page: node tests/test_web.mjs     needs Chrome, and what the two build.sh need
import assert from 'node:assert/strict';
import { execFile, execFileSync } from 'node:child_process';
import { readFileSync, writeFileSync } from 'node:fs';
import { after, before, test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { promisify } from 'node:util';
import { open, still } from './browser.mjs';

const ROOT = fileURLToPath(new URL('..', import.meta.url)), PAGE = ROOT + 'sota512.html', HARNESS = ROOT + 'build/test_harness.exe';
const BASH = process.env.BASH_EXE ?? 'C:/Program Files/Git/bin/bash.exe', run = promisify(execFile);          // the one of System32 is WSL's
const W = 320, H = 180, READY = '!button.disabled || bar.hidden';
const harness = (...args) => execFileSync(HARNESS, args.map(String), { maxBuffer: 1 << 28, stdio: ['ignore', 'pipe', 'ignore'] });
const sleep = seconds => new Promise(r => setTimeout(r, seconds * 1000));
const POOR = `const real = WebGL2RenderingContext.prototype.getExtension;
    WebGL2RenderingContext.prototype.getExtension = function (name) { return name == 'EXT_color_buffer_float' ? real.call(this, name) : null; };`;
let page, poor, times;

/** Mean difference with the exe, 0..255, of the pictures at some times; a number for each. */
async function differences(page, times) {
    const exe = harness('frames', W, H, W, ...times), size = W * H * 3, all = [];
    for (const [i, t] of times.entries()) {
        const web = await still(page, W, H, t);
        let sum = 0; for (let k = 0; k < size; k++) sum += Math.abs(web[k] - exe[i * size + k]);
        all.push(sum / size);
    }
    return all;
}

before(async () => {
    await Promise.all([['web/build.sh'], ['build.sh', 'build/test_harness.exe', 'tests/harness.c', '-mconsole']].map(args => run(BASH, args, { cwd: ROOT })));
    const cuts = harness('shots').toString().trim().split('\n').map(parseFloat);
    times = cuts.slice(1).map((end, i) => +((cuts[i] + end) / 2).toFixed(3));
    [page, poor] = await Promise.all(['', POOR].map(first => open(PAGE, first)));
    await Promise.all([page, poor].map(p => p.until(READY, 60)));
});
after(() => Promise.all([page, poor].map(p => p?.close())));

test('one file of at most 512 KB that asks for nothing else', async () => {
    const html = readFileSync(PAGE, 'latin1');
    assert.ok(html.length <= 524288, `${html.length} bytes`);
    assert.doesNotMatch(html, /https?:|\bsrc=|\bhref=|\bimport\b|fetch\(/);
    assert.deepEqual(await page.run('performance.getEntriesByType("resource").map(r => r.name)'), []);
});

test('every shot is the picture of the exe', async () => {
    const off = await differences(page, times);
    // the credits are the only small print, and drivers shrink that to 320 pixels each in their own way
    const bad = times.map((t, i) => [t, +off[i].toFixed(2)]).filter(([t, d]) => d > (t > 230 ? 4 : .5));
    assert.deepEqual(bad, [], `[second, difference] of ${times.length} shots`);
});

test('the sound is the sound of the exe', async () => {
    const pcm = harness('audio'), exe = new Int16Array(pcm.buffer, pcm.byteOffset, pcm.length / 2);
    assert.equal(await page.run('frames'), exe.length / 2);
    const web = Buffer.from(await page.run(`(() => { const b = new Uint8Array(Int16Array.from(left, x => x * 32768).buffer);
        let s = ''; for (let i = 0; i < b.length; i += 32768) s += String.fromCharCode(...b.subarray(i, i + 32768)); return btoa(s); })()`), 'base64');
    const left = new Int16Array(web.buffer, web.byteOffset, web.length / 2);
    const apart = []; for (let i = 0; i < left.length; i++) if (Math.abs(left[i] - exe[2 * i]) > 2) apart.push(i / 44100);
    // the filter of the exe still holds the last notes of the loader when the main tune starts, for a third of a millisecond
    assert.deepEqual(apart.filter(t => t < 25 || t > 25.0004), []);
});

test('a browser with nothing but plain WebGL2 draws the same', async () => {
    const some = times.filter((_, i) => i % 5 == 0), off = await differences(poor, some);
    assert.deepEqual(some.map((t, i) => [t, +off[i].toFixed(2)]).filter(([, d]) => d > 1), []);       // cuts without smooth edges
});

test('a viewer that forbids WebAssembly says what to do', async () => {
    const copy = ROOT + 'build/web/viewer.html';            // the rules of T3 Code for the HTML files it shows
    writeFileSync(copy, `<meta http-equiv="Content-Security-Policy" content="default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'">` + readFileSync(PAGE, 'utf8'));
    const viewer = await open(copy);
    try {
        await viewer.until('bar.hidden', 20);
        assert.equal(await viewer.run('label.textContent'), 'This viewer blocks WebAssembly. Open the page in a browser.');
    } finally { await viewer.close(); }
});

test('WebGL has nothing to complain about', async () => {
    assert.equal(await page.run('gl.getError()'), 0);
    assert.deepEqual(page.log, []);
});

test('a click plays it in its window, in time with the sound; the full screen comes and goes only when asked, and the show goes on', async () => {
    const page = await open(PAGE, '', ['--disable-features=CalculateNativeWinOcclusion']);      // a real window: a hidden Chrome refuses the full screen
    const click = async (x, y) => { for (const type of ['mouseMoved', 'mousePressed', 'mouseReleased']) await page.send('Input.dispatchMouseEvent', { type, x, y, button: 'left', clickCount: 1 }); };
    const press = async (key, code, windowsVirtualKeyCode) => { for (const type of ['keyDown', 'keyUp']) await page.send('Input.dispatchKeyEvent', { type, key, code, windowsVirtualKeyCode }); };
    const showsOn = async full => {
        await page.until(`!!document.fullscreenElement == ${full}`, 5); await sleep(1);
        const [sound, wide, whole, second] = await page.run('[playing?.state ?? "off", canvas.clientWidth, Math.min(innerWidth, innerHeight * 2.4), playing?.currentTime ?? 0]');
        assert.equal(sound, 'running');
        assert.ok(Math.abs(wide - whole) < 1, `the picture is ${wide} wide in a window of ${whole}`);
        assert.ok(second > heard, 'the show started again');
        heard = second;
    };
    let heard = 0;
    try {
        await page.send('Page.bringToFront');
        await page.until(READY, 60);
        await page.run(`(() => { window.seen = []; const real = gl.bufferData;      // floats 32 and 39 of the uniforms: width and second
            gl.bufferData = function (target, data, usage) {
                if (target == gl.UNIFORM_BUFFER && playing) {
                    const f = new Float32Array(data.buffer, data.byteOffset, 40), latency = playing.outputLatency || playing.baseLatency;
                    seen.push([performance.now(), f[39] - (playing.currentTime - .05 - latency), f[32], latency]);
                }
                real.call(gl, target, data, usage); }; })()`);
        await click(300, 300); await sleep(1);
        await showsOn(false);                       // nobody asked for the full screen
        await press('Escape', 'Escape', 27);
        await showsOn(false);
        await press('f', 'KeyF', 70);
        await showsOn(true);
        await page.run('seen.length = 0'); await sleep(5);
        const seen = await page.run('seen'), worst = Math.max(...seen.map(s => Math.abs(s[1])));
        const fps = 1000 * (seen.length - 1) / (seen.at(-1)[0] - seen[0][0]), screen = await page.run('[canvas.width, canvas.height, devicePixelRatio].join()');
        console.log(`${fps.toFixed(1)} pictures a second, ${(worst * 1000).toFixed(0)} ms from the sound at worst, sound latency ${seen.at(-1)[3]}, canvas ${screen}, pictures ${[...new Set(seen.map(s => s[2]))]}`);
        assert.ok(fps > 50, `${fps} pictures a second`);
        assert.ok(worst < .04, `picture and sound ${(worst * 1000).toFixed(0)} ms apart`);
        await page.run('document.exitFullscreen()');            // what Chrome does on Escape, before the page hears of it
        await showsOn(false);
        await page.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x: 400, y: 300 });        // the button shows when the pointer moves
        await click(...await page.run('(() => { const r = full.getBoundingClientRect(); return [r.x + r.width / 2, r.y + r.height / 2]; })()'));
        await showsOn(true);
        await press('f', 'KeyF', 70);
        await showsOn(false);
        assert.deepEqual(page.log, []);
    } finally { await page.close(); }
});
