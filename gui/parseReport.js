/*
 * parseReport.js - turns the text printed by ./pizza into plain objects.
 *
 * The formats come from: print_report() and dump_tokens() in src/main.c,
 * quad_print() in src/ir/quad.c, symtab_print() in src/semantic/symtab.c and
 * print_one() in src/common/diag.c. A change there needs a change here.
 */
'use strict';

const SECTION = /^=+ (Quadruples|Lexical and Syntax Errors|Semantic Errors and Warnings|Symbol Table|Summary) =+$/;
const DIAGNOSTIC = /^(Lexical error|Syntax error|Semantic error|Warning) at line (\d+)(?:, column (\d+))?: (.*)$/;
const SYMBOL = /^(\S+)\s+(\S+)\s+(\S+)\s+(\d+)\s+(\S+)\s+(\S+)\s+(\d+)\s+(\S+)\s+(\S+)\s+(.*)$/;
const QUAD = /^([A-Z]+)(?:\s+(.*))?$/;
const TOKEN = /^(\d+):(\d+)\t(\S+)\s+(.*)$/;

const BINARY = {
    ADD: '+', SUB: '-', MUL: '*', DIV: '/', MOD: '%',
    LT: '<', GT: '>', LE: '<=', GE: '>=', EQ: '==', NE: '!=',
    AND: '&&', OR: '||'
};

/* Splits "a, b, c" at the commas that are not inside a literal. */
function splitFields(text) {
    const fields = [];
    let field = '';
    let quote = '';
    for (let i = 0; i < text.length; i++) {
        const ch = text[i];
        if (quote) {
            field += ch;
            if (ch === '\\' && i + 1 < text.length)
                field += text[++i];
            else if (ch === quote)
                quote = '';
        } else if (ch === ',') {
            fields.push(field);
            field = '';
            if (text[i + 1] === ' ')
                i++;
        } else {
            if (ch === '"' || ch === "'")
                quote = ch;
            field += ch;
        }
    }
    fields.push(field);
    return fields;
}

/* One sentence that says what the quadruple does. */
function describe(op, a, b, r) {
    if (BINARY[op])
        return `${r} = ${a} ${BINARY[op]} ${b}`;
    switch (op) {
    case 'ASSIGN':   return `${r} = ${a}`;
    case 'NEG':      return `${r} = -${a}`;
    case 'NOT':      return `${r} = !${a}`;
    case 'LABEL':    return `Marks position ${r}`;
    case 'JMP':      return `Jump to ${r}`;
    case 'JZ':       return `If ${a} is false, jump to ${r}`;
    case 'JNZ':      return `If ${a} is true, jump to ${r}`;
    case 'PARAM':    return `Pass ${a} to the next call`;
    case 'CALL':     return `Call ${a} with ${b} value${b === '1' ? '' : 's'}${r ? `, result in ${r}` : ''}`;
    case 'RET':      return a ? `Return ${a}` : 'Return';
    case 'FUNC':     return `${a} starts`;
    case 'ENDFUNC':  return `${a} ends`;
    case 'CLASS':    return `Class ${a} starts`;
    case 'ENDCLASS': return `Class ${a} ends`;
    case 'NEW':      return `${r} = new ${a}`;
    case 'GETF':     return `${r} = ${a}.${b}`;
    case 'SETF':     return `${a}.${b} = ${r}`;
    default:         return '';
    }
}

function parseQuads(lines) {
    const quads = [];
    for (const raw of lines) {
        const m = QUAD.exec(raw);         /* "(none)" and similar do not match */
        if (!m)
            continue;
        const [a = '', b = '', r = ''] = m[2] ? splitFields(m[2]) : [];
        quads.push({ op: m[1], a, b, r, text: describe(m[1], a, b, r), raw });
    }
    return quads;
}

function parseDiagnostics(lines) {
    const list = [];
    for (const line of lines) {
        const m = DIAGNOSTIC.exec(line);
        if (m)                            /* column 0: the message has no column */
            list.push({ kind: m[1], line: Number(m[2]), column: Number(m[3] || 0), message: m[4] });
    }
    return list;
}

function parseSymbols(lines) {
    const symbols = [];
    for (const line of lines) {           /* the heading has no numbers: no match */
        const m = SYMBOL.exec(line);
        if (!m)
            continue;
        const [, name, kind, type, scope, scopeKind, owner, at, init, used, signature] = m;
        const where = owner === '-' ? `${scopeKind} ${scope}`
                    : scopeKind === 'global' ? 'global'
                    : `${scopeKind} ${owner}`;
        symbols.push({ name, kind, type, where, line: at, init, used, signature });
    }
    return symbols;
}

/* Returns null when the report is incomplete (the compiler stopped early). */
function parseReport(text) {
    const sections = {};
    let current = null;
    for (const line of text.split('\n')) {
        const m = SECTION.exec(line);
        if (m)
            current = sections[m[1]] = [];
        else if (current && line !== '')
            current.push(line);
    }
    if (!sections.Summary)
        return null;
    return {
        quads: parseQuads(sections.Quadruples),
        diagnostics: [
            ...parseDiagnostics(sections['Lexical and Syntax Errors']),
            ...parseDiagnostics(sections['Semantic Errors and Warnings'])
        ],
        symbols: parseSymbols(sections['Symbol Table'])
    };
}

/* Literals are printed as "lexeme<TAB>= value"; only the lexeme is kept. */
function lexemeOf(name, rest) {
    if (!/^(INT|FLOAT|CHAR|BOOL|STRING)_LIT$/.test(name))
        return rest;
    if (name !== 'STRING_LIT')
        return rest.slice(0, rest.lastIndexOf('\t= '));
    /* "abc"<TAB>= "abc": the value repeats the lexeme */
    const half = (rest.length - 3) / 2;
    if (Number.isInteger(half) && rest.slice(0, half) === rest.slice(half + 3))
        return rest.slice(0, half);
    return rest.slice(0, rest.lastIndexOf('\t= '));
}

function parseTokens(text) {
    const tokens = [];
    for (const line of text.split('\n')) {
        const m = TOKEN.exec(line);
        if (m)
            tokens.push({ at: `${m[1]}:${m[2]}`, name: m[3], text: lexemeOf(m[3], m[4]) });
    }
    return tokens;
}

module.exports = { parseReport, parseTokens };
