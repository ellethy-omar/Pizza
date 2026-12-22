/*
 * highlight.js - colours for one source line. Follows src/frontend/lexer.l;
 * a new reserved word there must be added to KEYWORDS.
 */
'use strict';

const KEYWORDS = new Set([
    'mozzarella', 'ranch', 'oven', 'olive', 'dough', 'empty', 'secretSauce',
    'taste', 'otherwise', 'knead', 'stir', 'until', 'slice', 'menu', 'dish',
    'houseSpecial', 'enough', 'skip', 'voila', 'recipe', 'bake', 'my', 'hot', 'cold'
]);

/* comment | start of a block comment | string or char | number | word */
const PIECE = /(\/\/.*)|(\/\*)|("(?:[^"\\]|\\.)*"?|'(?:[^'\\]|\\.)*'?)|(\d+(?:\.\d+)?)|([A-Za-z_]\w*)/g;

/*
 * inComment: the line starts inside a block comment.
 * Returns { parts: [{ text, look }], inComment } where look is 'k' (reserved
 * word), 'v' (value), 'c' (comment) or '' and inComment is the state after
 * the line.
 */
function highlightLine(line, inComment) {
    const parts = [];
    const add = (text, look) => { if (text) parts.push({ text, look }); };
    let pos = 0;

    /* Adds the comment that starts at pos; returns false if it stays open. */
    const blockComment = from => {
        const end = line.indexOf('*/', from);
        const stop = end < 0 ? line.length : end + 2;
        add(line.slice(pos, stop), 'c');
        pos = stop;
        return end >= 0;
    };

    if (inComment && !blockComment(0))
        return { parts, inComment: true };

    for (;;) {
        PIECE.lastIndex = pos;
        const m = PIECE.exec(line);
        if (!m)
            break;
        add(line.slice(pos, m.index), '');
        pos = m.index;
        if (m[2]) {
            if (!blockComment(pos + 2))
                return { parts, inComment: true };
            continue;
        }
        add(m[0], m[1] ? 'c' : m[3] || m[4] ? 'v' : KEYWORDS.has(m[0]) ? 'k' : '');
        pos += m[0].length;
    }
    add(line.slice(pos), '');
    return { parts, inComment: false };
}
