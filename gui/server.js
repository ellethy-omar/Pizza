/*
 * server.js - local web server for the Pizza compiler GUI.
 *
 *   make gui        build ./pizza, then start this server
 *   PORT=4000 make gui
 *
 * The compiler is a black box: POST /compile saves the source to a temporary
 * file, runs ./pizza on it and turns the printed report into JSON.
 * No npm packages. Must run where ./pizza runs (WSL or Linux).
 */
'use strict';

const http = require('http');
const fs = require('fs');
const os = require('os');
const path = require('path');
const { execFile } = require('child_process');
const { parseReport, parseTokens } = require('./parseReport');

const PORT = Number(process.env.PORT) || 3000;
const HOST = '127.0.0.1';                 /* this machine only */
const PIZZA = path.join(__dirname, '..', 'pizza');
const PUBLIC = path.join(__dirname, 'public');
const SAMPLES = path.join(__dirname, 'samples');

const MAX_SOURCE = 1024 * 1024;           /* bytes in one request */
const MAX_OUTPUT = 64 * 1024 * 1024;      /* bytes printed by the compiler */
const TIME_LIMIT = 10000;                 /* ms for one compiler run */

/* Samples appear in this order; any other .pz in samples/ comes after them. */
const SAMPLE_ORDER = ['margherita.pz', 'leftovers.pz', 'wrong_toppings.pz', 'in_a_hurry.pz'];

const CONTENT_TYPES = {
    '.html': 'text/html; charset=utf-8',
    '.css': 'text/css; charset=utf-8',
    '.js': 'text/javascript; charset=utf-8',
    '.woff2': 'font/woff2',
    '.txt': 'text/plain; charset=utf-8'
};

/* Runs ./pizza. Status 1 only means "the program has errors". */
function runPizza(args) {
    return new Promise((resolve, reject) => {
        const options = { timeout: TIME_LIMIT, killSignal: 'SIGKILL', maxBuffer: MAX_OUTPUT };
        execFile(PIZZA, args, options, (err, stdout, stderr) => {
            if (!err || err.code === 1)
                return resolve({ stdout, stderr });
            if (err.code === 'ENOENT')
                return reject(new Error('./pizza was not found. Run "make" first.'));
            if (err.code === 'ERR_CHILD_PROCESS_STDIO_MAXBUFFER')
                return reject(new Error('The compiler printed too much output.'));
            if (err.killed)
                return reject(new Error(`The compiler took longer than ${TIME_LIMIT / 1000} seconds and was stopped.`));
            if (err.signal)
                return reject(new Error(`The compiler crashed (${err.signal}).`));
            reject(new Error(stderr.trim() || err.message));
        });
    });
}

async function compile(source) {
    const dir = await fs.promises.mkdtemp(path.join(os.tmpdir(), 'pizza-gui-'));
    try {
        const file = path.join(dir, 'order.pz');
        await fs.promises.writeFile(file, source);
        const [report, tokens] = await Promise.all([
            runPizza([file]),
            runPizza(['--tokens', file])
        ]);
        const result = parseReport(report.stdout);
        if (result === null)              /* stopped before printing a report */
            throw new Error(report.stderr.trim() || 'The compiler did not print a full report.');
        result.tokens = parseTokens(tokens.stdout);
        return result;
    } finally {
        await fs.promises.rm(dir, { recursive: true, force: true });
    }
}

async function readSamples() {
    const rank = name => {
        const i = SAMPLE_ORDER.indexOf(name);
        return i < 0 ? SAMPLE_ORDER.length : i;
    };
    const names = (await fs.promises.readdir(SAMPLES))
        .filter(name => name.endsWith('.pz'))
        .sort((a, b) => rank(a) - rank(b) || a.localeCompare(b));
    return Promise.all(names.map(async name => ({
        name,
        source: await fs.promises.readFile(path.join(SAMPLES, name), 'utf8')
    })));
}

function readBody(req) {
    return new Promise((resolve, reject) => {
        const chunks = [];
        let size = 0;
        req.on('data', chunk => {
            size += chunk.length;
            if (size <= MAX_SOURCE)
                chunks.push(chunk);       /* past the limit: read on, keep nothing */
        });
        req.on('end', () => {
            if (size > MAX_SOURCE)
                reject(new Error('The program is too large (the limit is 1 MB).'));
            else
                resolve(Buffer.concat(chunks).toString('utf8'));
        });
        req.on('error', reject);
    });
}

function send(res, status, type, body) {
    res.writeHead(status, { 'Content-Type': type, 'Cache-Control': 'no-store' });
    res.end(body);
}

function sendJson(res, status, value) {
    send(res, status, 'application/json; charset=utf-8', JSON.stringify(value));
}

async function sendFile(res, urlPath) {
    const file = path.join(PUBLIC, urlPath === '/' ? 'index.html' : urlPath);
    const type = CONTENT_TYPES[path.extname(file)];
    if (!type || !file.startsWith(PUBLIC + path.sep))
        return send(res, 404, 'text/plain', 'Not found');
    let body;
    try {
        body = await fs.promises.readFile(file);
    } catch {
        return send(res, 404, 'text/plain', 'Not found');
    }
    send(res, 200, type, body);
}

async function handle(req, res) {
    const urlPath = decodeURIComponent(req.url.split('?')[0]);
    if (req.method === 'POST' && urlPath === '/compile')
        return sendJson(res, 200, await compile(await readBody(req)));
    if (req.method !== 'GET')
        return send(res, 405, 'text/plain', 'Method not allowed');
    if (urlPath === '/samples')
        return sendJson(res, 200, await readSamples());
    return sendFile(res, urlPath);
}

const server = http.createServer((req, res) => {
    handle(req, res).catch(err => {
        if (!res.headersSent)
            sendJson(res, 500, { error: err.message });
        else
            res.end();
    });
});

server.on('error', err => {
    if (err.code === 'EADDRINUSE')
        console.error(`Port ${PORT} is already in use. Try: PORT=${PORT + 1} make gui`);
    else
        console.error(err.message);
    process.exit(1);
});

if (process.platform === 'win32') {
    console.error('./pizza is a Linux program, so start the GUI inside WSL: wsl make gui');
    process.exit(1);
}

server.listen(PORT, HOST, () => {
    console.log(`Pizza compiler GUI: http://localhost:${PORT}  (Ctrl+C to stop)`);
});
