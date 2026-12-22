/*
 * app.js - behaviour of the Pizza compiler GUI.
 *
 * The program is checked automatically when the user stops typing:
 *   errors     they are shown at once
 *   no errors  nothing is shown until the user presses "Bake it"
 *
 * state.mode says what is on the screen:
 *   blank    the editor is empty
 *   dirty    edited, not checked yet
 *   ready    checked: no errors, waiting for "Bake it"
 *   bad      checked: only the errors are shown
 *   baked    "Bake it" or "Next stage" was pressed: the full result, replayed
 *            one stage at a time
 *   failed   the server or the compiler could not run
 */
'use strict';

const CHECK_DELAY = 1000;   /* ms without typing before the automatic check */
const STAGE_TIME = 800;     /* ms per stage while baking */
const SCAN_TIME = 1000;     /* ms, at most, for the lexer to walk the source */
const SCAN_LINE_TIME = 60;  /* ms per line in a short program */
const STAGES = 5;           /* lexer, parser, semantic checks, symbols, quads */
const LINE_HEIGHT = 25;     /* px, as in style.css */
const OWN_FILE = 'my_order.pz';

const $ = id => document.getElementById(id);
const el = {
    files: $('files'), step: $('step'), bake: $('bake'), kitchen: $('kitchen'),
    baker: $('baker'), quip: $('quip'), under: $('under'),
    fileName: $('fileName'), lineCount: $('lineCount'),
    numbers: $('numbers'), lines: $('lines'), source: $('source'),
    copy: $('copy'), view: $('view'),
    stages: [...document.querySelectorAll('.stage')],
    tabs: [...document.querySelectorAll('.tabs [data-tab]')]
};

const files = [];           /* { name, source }; source keeps the user's edits */
let file = null;            /* the open one */

const state = {
    mode: 'blank',
    result: null,           /* { quads, diagnostics, symbols, tokens } */
    source: '',             /* the text that result belongs to */
    stale: false,           /* edited since: errors stay until the next check */
    stage: STAGES,          /* baked: the stage at work, STAGES = finished */
    scan: 0,                /* line the lexer is reading, 0 = none */
    tab: null,              /* chosen by the user, null = automatic */
    picked: null,           /* index of the clicked error */
    failure: ''
};

let checkTimer = 0;
let bakeTimer = 0;
let copyTimer = 0;
let request = null;         /* AbortController of the running compile */

/* ====================================================================== */
/* Compiling                                                              */
/* ====================================================================== */

/* Stops everything pending: the check, the animation and the request. */
function cancelWork() {
    clearTimeout(checkTimer);
    clearTimeout(bakeTimer);
    if (request)
        request.abort();
    request = null;
}

/* Compiles the open file. Returns false if something newer replaced this
 * request or it failed; a failure is already on the screen. */
async function compile() {
    cancelWork();
    const mine = request = new AbortController();
    const source = file.source;
    let result;
    try {
        const response = await fetch('/compile', { method: 'POST', body: source, signal: mine.signal });
        result = await response.json();
        if (!response.ok)
            throw new Error(result.error);
    } catch (err) {
        if (request !== mine)
            return false;
        request = null;
        const offline = err instanceof TypeError;   /* fetch could not connect */
        show({
            mode: 'failed', result: null,
            failure: offline ? 'The GUI server is not answering. Start it again with "make gui".' : err.message
        });
        return false;
    }
    if (request !== mine)
        return false;
    request = null;
    state.result = result;
    state.source = source;
    return true;
}

/* Replaces the state on the screen; whatever is not given is reset. */
function show(changes) {
    Object.assign(state, { stale: false, stage: STAGES, scan: 0, tab: null, picked: null }, changes);
    render();
}

const isBlank = () => file.source.trim() === '';
const isWarning = d => d.kind === 'Warning';

/* The automatic check: shows errors, never the output. */
async function check() {
    if (isBlank()) {
        cancelWork();
        show({ mode: 'blank', result: null });
        return;
    }
    if (await compile())
        show({ mode: state.result.diagnostics.some(d => !isWarning(d)) ? 'bad' : 'ready' });
}

/* The full result, starting at the first stage. */
async function startBaking() {
    if (isBlank()) {
        cancelWork();
        show({ mode: 'blank', result: null });
        el.source.focus();
        return false;
    }
    if (!await compile())
        return false;
    show({ mode: 'baked', stage: 0 });
    return true;
}

async function bake() {
    if (!await startBaking())
        return;
    if (matchMedia('(prefers-reduced-motion: reduce)').matches) {
        show({ mode: 'baked' });
        return;
    }
    const total = splitLines(state.source).length;
    const duration = Math.min(total * SCAN_LINE_TIME, SCAN_TIME);
    const start = performance.now();
    const next = () => {
        state.stage++;
        state.scan = 0;
        render();
        if (state.stage < STAGES)
            bakeTimer = setTimeout(next, STAGE_TIME);
    };
    const scan = () => {
        const done = (performance.now() - start) / duration;
        if (done >= 1) {
            next();
            return;
        }
        state.scan = Math.floor(done * total) + 1;
        renderMarks();
        bakeTimer = setTimeout(scan, 30);
    };
    scan();
}

function nextStage() {
    if (state.mode !== 'baked') {
        startBaking();
        return;
    }
    clearTimeout(bakeTimer);
    show({ mode: 'baked', stage: state.stage >= STAGES ? 0 : state.stage + 1 });
}

/* ====================================================================== */
/* What the baker thinks                                                  */
/* ====================================================================== */

const plural = (n, word) => `${n} ${word}${n === 1 ? '' : 's'}`;
const count = kind => state.result.diagnostics.filter(d => d.kind === kind).length;

/* The diagnostics that may be on the screen now. */
function visibleDiagnostics() {
    if (state.mode === 'bad')
        return state.result.diagnostics;
    if (state.mode !== 'baked')
        return [];
    const foundAt = { 'Lexical error': 0, 'Syntax error': 1, 'Semantic error': 2, 'Warning': 2 };
    return state.result.diagnostics.filter(d => state.stage > foundAt[d.kind]);
}

function moodFor(seen) {
    if (seen.some(d => d.kind === 'Lexical error' || d.kind === 'Syntax error'))
        return 'furious';
    if (seen.some(d => d.kind === 'Semantic error'))
        return 'annoyed';
    if (state.mode !== 'baked')
        return 'waiting';
    if (state.stage < STAGES)
        return 'working';
    return seen.length ? 'suspicious' : 'happy';
}

/* The compiler reports a missing ')' as an unexpected '{' or ';'. Walks back
 * over the tokens of that statement to find the '(' that is still open and
 * returns the word before it, or null if every '(' is closed. */
function unclosedParen(d) {
    const found = d.kind === 'Syntax error' && d.message.match(/^unexpected '([{;])'/);
    if (!found)
        return null;
    const tokens = state.result.tokens;
    const at = tokens.findIndex(t => t.at === `${d.line}:${d.column}`);
    const isSemicolon = found[1] === ';';

    /* knead (x > ;) is a stray ';', not a missing ')' */
    if (isSemicolon) {
        let opened = 0;
        for (let i = at + 1; i < tokens.length && !/^[{};]$/.test(tokens[i].text); i++) {
            if (tokens[i].text === '(')
                opened++;
            else if (tokens[i].text === ')' && opened-- === 0)
                return null;
        }
    }

    let closed = 0;
    let open = -1;
    for (let i = at - 1; i >= 0 && !/^[{}]$/.test(tokens[i].text); i--) {
        if (isSemicolon && tokens[i].text === ';')
            break;
        if (tokens[i].text === ')')
            closed++;
        else if (tokens[i].text === '(' && closed > 0)
            closed--;
        else if (tokens[i].text === '(')
            open = i;                 /* keep the outermost one */
    }
    /* the ';' inside a slice header does not end the statement */
    if (open < 1 || (isSemicolon && tokens[open - 1].name === 'KW_FOR'))
        return null;
    return tokens[open - 1].text;
}

/* How to fix it, where the compiler's message does not say so; else null. */
function hintFor(d) {
    const paren = unclosedParen(d);
    if (paren)
        return `The ( after '${paren}' is never closed: add the missing ).`;
    if (/^declaration of .* must be at the beginning/.test(d.message))
        return 'Move this line up, right after the { of its block. In a dish, put it in its own { }.';
    if (/^(function|class) .* cannot be declared inside/.test(d.message))
        return 'Move it out, to the top level of the file. If it is there already, a } is missing above it.';
    if (/may end without a 'voila'$/.test(d.message))
        return 'Some way through it reaches the last } with no voila. Add one at the end, or an otherwise that has one.';
    return null;
}

function complain(d) {
    const m = d.message;
    let x;
    if ((x = unclosedParen(d)))
        return `Line ${d.line}! You opened a ( after '${x}' and never closed it! Were you born in a barn?!`;
    if ((x = m.match(/^'(.+?)' may end without a 'voila'/)))
        return `'${x[1]}' on line ${d.line} sometimes comes back with an empty plate! Where is my voila?!`;
    if (d.kind === 'Warning' && (x = m.match(/^'(.+?)' declared but never used/)))
        return `You ordered '${x[1]}' on line ${d.line} and never touched it. What a waste!`;
    if (d.kind === 'Syntax error' && (x = m.match(/^unexpected (.+?)(?:, expecting .*)?$/)))
        return x[1] === 'end of file'
            ? 'You stopped in the middle of the order! Where is the rest?!'
            : `Line ${d.line}! What is this ${x[1]} doing in my kitchen?! Get it out!`;
    if ((x = m.match(/^(function|class) '(.+?)' cannot be declared inside/)))
        return `Line ${d.line}! A whole ${x[1]} '${x[2]}' stuffed in there?! This is not a calzone! Take it out!`;
    if ((x = m.match(/^declaration of '(.+?)' must be at the beginning/)))
        return `Line ${d.line}! You bring me '${x[1]}' when we are already cooking?! Ingredients come first!`;
    if ((x = m.match(/^cannot (?:initialize|assign).*?'(.+?)' of type (\w+).*type (\w+)/)))
        return `Line ${d.line}: '${x[1]}' is ${x[2]}. You gave me ${x[3]}. Wake up!`;
    if (/^\w+ by zero/.test(m))
        return `Line ${d.line}: cut a pizza into zero slices? Have you lost your mind?`;
    if ((x = m.match(/^class '(.+?)' has no \w+ '(.+?)'/)))
        return `Line ${d.line}: my ${x[1]} has no '${x[2]}'. Did you even read the recipe?`;
    if ((x = m.match(/'(.+?)' expects (\d+) argument.*but (\d+)/)))
        return `Line ${d.line}: '${x[1]}' takes ${x[2]}. You brought ${x[3]}. Unbelievable!`;
    return `Line ${d.line}! ${m[0].toUpperCase()}${m.slice(1)}!`;
}

/* The two lines in the speech bubble. */
function speech(seen) {
    if (seen.length) {
        const kinds = ['Lexical error', 'Syntax error', 'Semantic error', 'Warning'];
        const totals = kinds
            .map(kind => [kind, seen.filter(d => d.kind === kind).length])
            .filter(([, n]) => n > 0)
            .map(([kind, n]) => plural(n, kind.toLowerCase()))
            .join(' and ');
        const advice = state.stale ? 'I will look again when you stop typing.'
            : seen.some(d => d.kind === 'Lexical error' || d.kind === 'Syntax error') ? 'No quadruples until this is fixed.'
            : seen.some(d => d.kind === 'Semantic error') ? 'Click a complaint to see its line.'
            : 'The program still compiles.';
        return [complain(seen[state.picked] || seen[0]), `${totals}. ${advice}`];
    }
    switch (state.mode) {
    case 'blank':
        return ['Well? What are we making?', 'Write some Pizza code, or pick one of the orders above.'];
    case 'dirty':
        return ['Keep going, I am watching.', 'I will check your code when you stop typing.'];
    case 'ready':
        return ['Hmm. I see no mistakes. Shall we bake it?', 'Press "Bake it" to see the output.'];
    case 'failed':
        return ['The oven is broken!', state.failure];
    }
    if (state.stage < STAGES)
        return [[
            'Right, show me what you have got.',
            'Shaping the dough. Stay focused!',
            'I taste everything. Everything!',
            'Every jar labelled. No excuses.',
            'Into the oven. Move!'
        ][state.stage], ''];
    return ['Finally! That is beautiful. Well done.',
        `${plural(state.result.quads.length, 'quadruple')}, ${plural(state.result.symbols.length, 'name')} in the symbol table, no errors.`];
}

/* ====================================================================== */
/* Drawing                                                                */
/* ====================================================================== */

/* Creates an element; text is never treated as HTML. */
function make(tag, className, text) {
    const node = document.createElement(tag);
    if (className)
        node.className = className;
    if (text !== undefined)
        node.textContent = text;
    return node;
}

function setText(node, text) {
    if (node.textContent !== text)   /* avoids repeated screen reader messages */
        node.textContent = text;
}

function render() {
    const seen = visibleDiagnostics();
    const mood = moodFor(seen);
    if (el.kitchen.dataset.mood !== mood) {
        el.kitchen.dataset.mood = mood;
        el.baker.innerHTML = bakerSvg(mood);
    }
    const [quip, under] = speech(seen);
    setText(el.quip, quip);
    setText(el.under, under);
    const tab = state.tab || automaticTab(seen);
    renderStages(tab);
    renderMarks();
    renderOutput(tab, seen);
}

/* { look, say } for each card on the shelf. */
function stageCards() {
    const waiting = { look: 'idle', say: 'Waiting' };
    if (state.mode !== 'baked' && state.mode !== 'bad' && state.mode !== 'ready')
        return Array(STAGES).fill(waiting);

    const r = state.result;
    const baked = state.mode === 'baked';
    const lexical = count('Lexical error');
    const syntax = count('Syntax error');
    const semantic = count('Semantic error');
    const warnings = baked ? count('Warning') : 0;
    const bad = n => ({ look: 'bad', say: plural(n, 'error') });
    const good = say => ({ look: 'good', say });
    const cards = [
        lexical ? bad(lexical) : good(baked ? plural(r.tokens.length, 'token') : 'No errors'),
        syntax ? bad(syntax) : good('No errors'),
        semantic ? bad(semantic) : warnings ? { look: 'warn', say: plural(warnings, 'warning') } : good('No errors'),
        good(plural(r.symbols.length, 'name')),
        lexical + syntax ? { look: 'skipped', say: 'Not made' } : good(plural(r.quads.length, 'line'))
    ];
    if (!baked)
        return [...cards.slice(0, 3), waiting, waiting];
    return cards.map((card, i) =>
        i < state.stage ? card : i === state.stage ? { look: 'now', say: 'Working' } : waiting);
}

function renderStages(tab) {
    const cards = stageCards();
    el.stages.forEach((button, i) => {
        button.dataset.look = cards[i].look;
        button.setAttribute('aria-pressed', button.dataset.tab === tab);
        setText(button.querySelector('.stage-say'), cards[i].say);
    });
}

function automaticTab(seen) {
    if (state.mode === 'bad')
        return 'errors';
    if (state.mode !== 'baked')
        return 'quads';
    if (state.stage < STAGES)
        return ['tokens', 'errors', 'errors', 'symbols', 'quads'][state.stage];
    return seen.some(d => !isWarning(d)) ? 'errors' : 'quads';
}

/* Title and text shown instead of an output, or null if there is one. */
function emptyMessage(tab, seen) {
    if (state.mode === 'failed')
        return ['Nothing to show', state.failure];
    if (state.mode === 'blank')
        return ['The counter is empty', 'Write some Pizza code on the left, or pick one of the orders at the top.'];
    if (state.mode === 'dirty')
        return ['Not baked yet', 'Your code is checked when you stop typing. Errors show up here by themselves.'];
    if (state.mode === 'ready')
        return ['Ready for the oven', 'No errors found. Press "Bake it" to see the quadruples, the symbol table and the tokens.'];
    if (state.mode === 'bad')
        return tab === 'errors' ? null : ['Not baked yet', 'The automatic check only looks for errors. Press "Bake it" to see this part.'];

    const readyAfter = { tokens: 0, errors: 1, symbols: 3, quads: 4 };
    if (state.stage <= readyAfter[tab])
        return ['Still in the kitchen', 'This part has not been reached yet.'];
    if (tab === 'errors' && !seen.length)
        return ['No complaints', state.stage > 2 ? 'No errors and no warnings in this program.' : 'No errors so far.'];
    if (tab === 'quads' && !state.result.quads.length)
        return ['Nothing left the oven', count('Lexical error') + count('Syntax error')
            ? 'Quadruples are not made for a program with lexical or syntax errors.'
            : 'This program does not need any quadruples.'];
    if (tab === 'symbols' && !state.result.symbols.length)
        return ['No jars to label', 'This program does not declare any names.'];
    if (tab === 'tokens' && !state.result.tokens.length)
        return ['Nothing to chop', 'This program has no tokens.'];
    return null;
}

let shown = {};   /* what the output panel holds, to skip needless redraws */

function renderOutput(tab, seen) {
    const empty = emptyMessage(tab, seen);
    for (const button of el.tabs) {
        button.setAttribute('aria-pressed', button.dataset.tab === tab);
        if (button.dataset.tab === 'errors')
            setText(button, seen.length ? `Errors (${seen.length})` : 'Errors');
    }
    el.copy.hidden = tab !== 'quads' || empty !== null;

    const now = { tab, result: state.result, count: seen.length, empty: empty ? empty.join('\n') : '' };
    if (Object.keys(now).some(key => now[key] !== shown[key])) {
        const top = tab === shown.tab && tab === 'errors' ? el.view.scrollTop : 0;
        el.view.replaceChildren(empty ? emptyView(empty) : VIEWS[tab](seen));
        el.view.scrollTop = top;
        shown = now;
    }
    el.view.querySelectorAll('.complaint').forEach((button, i) =>
        button.setAttribute('aria-pressed', i === state.picked));
}

function emptyView([title, text]) {
    const box = make('div', 'empty');
    box.append(make('p', '', title), make('p', '', text));
    return box;
}

/* columns: [heading, width in %, cell class, row => text] */
function table(name, label, columns, rows) {
    const node = make('table', name);
    node.setAttribute('aria-label', label);
    const head = node.createTHead().insertRow();
    for (const [heading, width] of columns) {
        const th = make('th', '', heading);
        th.scope = 'col';
        th.style.width = `${width}%`;
        head.append(th);
    }
    const body = node.createTBody();
    rows.forEach((row, i) => {
        const tr = body.insertRow();
        for (const [, , look, text] of columns)
            tr.append(make('td', look, text(row, i)));
    });
    return node;
}

const VIEWS = {
    quads: () => table('quads', 'Quadruples', [
        ['Line', 7, 'dim', (q, i) => i + 1],
        ['Operation', 14, 'code strong', q => q.op],
        ['Arg 1', 17, 'code', q => q.a],
        ['Arg 2', 13, 'code', q => q.b],
        ['Result', 15, 'code', q => q.r],
        ['Description', 34, '', q => q.text]
    ], state.result.quads),

    symbols: () => table('symbols', 'Symbol table', [
        ['Name', 18, 'code strong', s => s.name],
        ['Kind', 11, '', s => s.kind],
        ['Type', 11, '', s => s.type],
        ['Scope', 20, '', s => s.where],
        ['Line', 7, '', s => s.line],
        ['Init', 7, '', s => s.init],
        ['Used', 8, '', s => s.used],
        ['Signature', 18, 'code', s => s.signature]
    ], state.result.symbols),

    tokens: () => table('tokens', 'Tokens', [
        ['Position', 20, '', t => t.at],
        ['Token', 35, 'code strong', t => t.name],
        ['Text', 45, 'code', t => t.text]
    ], state.result.tokens),

    errors: seen => {
        const lines = splitLines(state.source);
        const list = make('div');
        seen.forEach((d, i) => {
            const button = make('button', isWarning(d) ? 'complaint warn' : 'complaint');
            button.type = 'button';
            button.append(
                make('span', 'where', `${d.kind}, line ${d.line}${d.column ? `, column ${d.column}` : ''}`),
                make('span', 'message', d.message));
            const hint = hintFor(d);
            if (hint)
                button.append(make('span', 'hint', hint));
            const text = lines[d.line - 1] || '';
            if (text.trim())
                button.append(snippet(text, d.column));
            button.addEventListener('click', () => pick(i));
            list.append(button);
        });
        return list;
    }
};

/* The source line without its indentation, and a ^ under the column. */
function snippet(text, column) {
    const indent = text.length - text.trimStart().length;
    const node = make('span', 'snippet', text.trim());
    if (column > 0) {
        const before = text.slice(indent, columnToIndex(text, column));
        node.append('\n' + before.replace(/[^\t]/gu, ' '), make('span', 'caret', '^'));
    }
    return node;
}

/* ====================================================================== */
/* Editor                                                                 */
/* ====================================================================== */

const splitLines = text => text.split('\n');

/* The compiler counts characters, JavaScript strings count UTF-16 units. */
const columnToIndex = (text, column) => [...text].slice(0, column - 1).join('').length;

let drawn = [];   /* one key per drawn line; only changed lines are redrawn */

function renderSource() {
    const lines = splitLines(file.source);
    let inComment = false;
    lines.forEach((line, i) => {
        const key = (inComment ? '*' : ' ') + line;
        const { parts, inComment: after } = highlightLine(line, inComment);
        inComment = after;
        if (drawn[i] === key)
            return;
        if (i >= drawn.length) {
            el.lines.append(make('div'));
            el.numbers.append(make('div', '', i + 1));
        }
        el.lines.children[i].replaceChildren(...parts.map(p => make('span', p.look, p.text)));
        drawn[i] = key;
    });
    while (drawn.length > lines.length) {
        el.lines.lastChild.remove();
        el.numbers.lastChild.remove();
        drawn.pop();
    }
    el.fileName.textContent = file.name;
    el.lineCount.textContent = plural(lines.length, 'line');
    syncScroll();
}

function syncScroll() {
    const { scrollLeft, scrollTop } = el.source;
    el.lines.style.transform = `translate(${-scrollLeft}px, ${-scrollTop}px)`;
    el.numbers.style.transform = `translateY(${-scrollTop}px)`;
}

let marked = new Map();   /* line number -> mark on the screen */

/* Colours the lines that have errors, warnings or the lexer on them. */
function renderMarks() {
    const seen = visibleDiagnostics();
    const marks = new Map();
    /* After an edit that adds or removes lines the old numbers are wrong. */
    if (!state.stale || splitLines(state.source).length === drawn.length) {
        for (const d of seen)
            if (marks.get(d.line) !== 'bad')
                marks.set(d.line, isWarning(d) ? 'warn' : 'bad');
        const picked = seen[state.picked];
        if (picked)
            marks.set(picked.line, `${marks.get(picked.line)}-focus`);
    }
    if (state.scan)
        marks.set(state.scan, 'scan');

    for (const line of marked.keys())
        if (!marks.has(line))
            setMark(line, null);
    for (const [line, mark] of marks)
        setMark(line, mark);
    marked = marks;
}

function setMark(line, mark) {
    for (const node of [el.lines.children[line - 1], el.numbers.children[line - 1]]) {
        if (!node)
            continue;
        if (mark)
            node.dataset.mark = mark;
        else
            delete node.dataset.mark;
    }
}

/* Selects an error and puts the cursor where it is. */
function pick(i) {
    state.picked = i;
    render();
    const d = visibleDiagnostics()[i];
    const lines = splitLines(file.source);
    const row = Math.min(d.line, lines.length) - 1;
    const text = lines[row];
    const index = d.column ? columnToIndex(text, d.column) : text.length - text.trimStart().length;
    const pos = lines.slice(0, row).reduce((sum, line) => sum + line.length + 1, 0) + index;
    el.source.focus({ preventScroll: true });
    el.source.setSelectionRange(pos, pos);
    el.source.scrollTop = Math.max(0, (row + 0.5) * LINE_HEIGHT - el.source.clientHeight / 2);
    const x = columnX(el.lines.children[row], index);
    el.source.scrollLeft = x > el.source.clientWidth - 40 ? x - el.source.clientWidth / 2 : 0;
    syncScroll();
    el.source.closest('.panel').scrollIntoView({ block: 'nearest' });
}

/* Distance in px from the start of a drawn line to a character in it. */
function columnX(node, index) {
    const range = document.createRange();
    range.setStart(node, 0);
    range.setEnd(node, node.childNodes.length);
    let left = index;
    for (const span of node.childNodes) {
        if (left <= span.textContent.length) {
            range.setEnd(span.firstChild, left);
            break;
        }
        left -= span.textContent.length;
    }
    return range.collapsed ? 0 : range.getBoundingClientRect().width;
}

function onEdit() {
    file.source = el.source.value;
    cancelWork();
    /* Errors stay visible until the next check, so the page does not flicker
     * while typing. Any other output is out of date and goes away. */
    const keepErrors = state.result !== null && !isBlank() &&
        visibleDiagnostics().some(d => !isWarning(d));
    renderSource();
    if (keepErrors)
        show({ mode: 'bad', stale: true });
    else
        show({ mode: isBlank() ? 'blank' : 'dirty', result: null });
    if (!isBlank())
        checkTimer = setTimeout(check, CHECK_DELAY);
}

/* execCommand keeps the browser's undo history, setting .value loses it. */
function insertText(text) {
    document.execCommand('insertText', false, text);
}

let tabLeaves = false;   /* Escape was pressed: the next Tab moves the focus */

function onKeyDown(event) {
    if (event.isComposing)
        return;
    const plain = !event.ctrlKey && !event.metaKey && !event.altKey && !event.shiftKey;
    if (event.key === 'Enter' && (event.ctrlKey || event.metaKey)) {
        event.preventDefault();
        bake();
    } else if (event.key === 'Tab' && plain && !tabLeaves) {
        event.preventDefault();
        insertText('    ');
    } else if (event.key === 'Enter' && plain) {
        /* keep the indentation of the current line, one step more after { */
        const before = el.source.value.slice(0, el.source.selectionStart);
        const line = before.slice(before.lastIndexOf('\n') + 1);
        event.preventDefault();
        insertText('\n' + line.match(/^[ \t]*/)[0] + (/\{\s*$/.test(line) ? '    ' : ''));
    }
    tabLeaves = event.key === 'Escape';
}

/* A } typed alone on an indented line goes one step back. */
function onBeforeInput(event) {
    const { selectionStart: start, selectionEnd: end, value } = el.source;
    if (event.inputType !== 'insertText' || event.data !== '}' || start !== end)
        return;
    const line = value.slice(value.lastIndexOf('\n', start - 1) + 1, start);
    if (start > 0 && /^ {4,}$/.test(line)) {
        event.preventDefault();
        el.source.setSelectionRange(start - 4, start);
        insertText('}');
    }
}

/* ====================================================================== */
/* Files, buttons, start                                                  */
/* ====================================================================== */

function openFile(next) {
    file = next;
    el.source.value = file.source;
    file.source = el.source.value;   /* the browser turns CRLF into LF */
    el.source.scrollTop = el.source.scrollLeft = 0;
    for (const button of el.files.children)
        button.setAttribute('aria-pressed', button.textContent === file.name);
    cancelWork();
    renderSource();
    show({ mode: isBlank() ? 'blank' : 'dirty', result: null });
    check();
}

async function copyQuads() {
    let label = 'Copied';
    try {
        await navigator.clipboard.writeText(state.result.quads.map(q => q.raw).join('\n') + '\n');
    } catch {
        label = 'Copy failed';
    }
    el.copy.textContent = label;
    clearTimeout(copyTimer);
    copyTimer = setTimeout(() => { el.copy.textContent = 'Copy quads'; }, 1500);
}

async function start() {
    let samples = [];
    try {
        const response = await fetch('/samples');
        if (response.ok)
            samples = await response.json();
    } catch {
        /* the check in openFile() reports a server that is down */
    }
    files.push(...samples, { name: OWN_FILE, source: '' });
    for (const f of files) {
        const button = make('button', '', f.name);
        button.type = 'button';
        button.addEventListener('click', () => openFile(f));
        el.files.append(button);
    }

    el.source.addEventListener('input', onEdit);
    el.source.addEventListener('beforeinput', onBeforeInput);
    el.source.addEventListener('keydown', onKeyDown);
    el.source.addEventListener('scroll', syncScroll);
    el.bake.addEventListener('click', bake);
    el.step.addEventListener('click', nextStage);
    el.copy.addEventListener('click', copyQuads);
    for (const button of [...el.stages, ...el.tabs])
        button.addEventListener('click', () => {
            state.tab = button.dataset.tab;
            render();
        });

    openFile(files[0]);
}

start();
