/*
 * baker.js - the baker drawing. bakerSvg(mood) returns the SVG text for one of:
 * waiting, working, happy, suspicious, annoyed, furious.
 */
'use strict';

const BAKER_BROWS = {
    waiting: ['M100 124 Q114 116 128 122', 'M152 122 Q166 116 180 124'],
    working: ['M100 126 Q114 120 128 126', 'M152 126 Q166 120 180 126'],
    happy: ['M98 124 Q112 110 128 120', 'M152 120 Q168 110 182 124'],
    suspicious: ['M100 130 L128 134', 'M152 118 Q168 106 182 118'],
    annoyed: ['M98 126 L128 138', 'M182 126 L152 138'],
    furious: ['M94 118 L130 140', 'M186 118 L150 140']
};

function bakerSvg(mood) {
    const is = (...moods) => moods.includes(mood);
    const v = {
        waiting: is('waiting'), working: is('working'), happy: is('happy'),
        suspicious: is('suspicious'), annoyed: is('annoyed'), furious: is('furious'),
        label: 'The baker is ' + mood,
        smileEyes: is('happy'), openEyes: !is('happy'), lids: is('annoyed', 'furious'),
        lx: is('suspicious') ? 121 : 115,
        rx: is('suspicious') ? 171 : 165,
        ly: is('working') ? 152 : 147,
        mSmile: is('happy'), mFlat: is('waiting', 'working', 'suspicious'), mFrown: is('annoyed'),
        browL: BAKER_BROWS[mood][0], browR: BAKER_BROWS[mood][1],
        skin: is('furious') ? '#ee6247' : is('annoyed') ? '#f0946f' : '#f3bd92',
        shade: is('furious') ? '#c93f2b' : is('annoyed') ? '#d67450' : '#dd9a6b',
        cheek: is('furious') ? '#d8432f' : is('annoyed') ? '#e67a57' : '#eea27c'
    };
    return `<svg viewBox="-40 -10 360 330" width="100%" height="100%" role="img" aria-label="${v.label}">
${v.furious ? `<g fill="#ffffff" opacity="0.92"><circle cx="50" cy="146" r="13"></circle><circle cx="30" cy="132" r="17"></circle><circle cx="6" cy="112" r="21"></circle><circle cx="230" cy="146" r="13"></circle><circle cx="250" cy="134" r="16"></circle><circle cx="272" cy="118" r="19"></circle></g>` : ''}
<path d="M26 330 C24 256 70 228 140 228 C210 228 256 256 254 330 Z" fill="#ffffff"></path>
<path d="M190 236 C232 248 256 276 254 330 L204 330 C212 296 206 262 190 236 Z" fill="#dfe7e8"></path>
<g fill="#e8eeef" stroke="#9fb0b4" stroke-width="2"><circle cx="112" cy="272" r="6"></circle><circle cx="172" cy="272" r="6"></circle><circle cx="112" cy="300" r="6"></circle><circle cx="172" cy="300" r="6"></circle></g>
<path d="M172 242 L160 270 L98 252" fill="none" stroke="#c3cfd2" stroke-width="3" stroke-linejoin="round"></path>
<rect x="116" y="196" width="48" height="42" fill="${v.shade}"></rect>
<path d="M100 220 Q140 250 180 220 L188 240 L160 256 L140 240 L120 256 L92 240 Z" fill="#ffffff" stroke="#c3cfd2" stroke-width="3" stroke-linejoin="round"></path>
<ellipse cx="78" cy="156" rx="13" ry="17" fill="${v.shade}"></ellipse><ellipse cx="202" cy="156" rx="13" ry="17" fill="${v.shade}"></ellipse>
<path d="M77 144 C77 94 98 72 140 72 C182 72 203 94 203 144 C203 176 196 196 180 210 C166 222 154 225 140 225 C126 225 114 222 100 210 C84 196 77 176 77 144 Z" fill="${v.skin}"></path>
<path d="M203 144 C203 176 196 196 180 210 C170 218 160 223 150 224 C178 206 192 180 190 130 C198 130 203 134 203 144 Z" fill="${v.shade}" opacity="0.45"></path>
<path d="M134 218 L146 218" stroke="${v.shade}" stroke-width="3" stroke-linecap="round"></path>
<path d="M78 150 C72 126 74 98 90 80 L106 94 C96 102 92 112 91 126 L88 150 Z" fill="#a08f72"></path><path d="M202 150 C208 126 206 98 190 80 L174 94 C184 102 188 112 189 126 L192 150 Z" fill="#8d7c62"></path>
<path d="M78 128 C70 100 72 76 86 64 C88 50 100 40 114 40 C122 28 140 22 156 28 C168 20 186 22 196 30 C192 34 190 36 188 39 C204 44 212 60 208 72 C214 90 208 112 202 128 C198 110 192 100 182 96 C170 90 156 94 140 97 C122 100 108 96 98 101 C88 106 82 114 78 128 Z" fill="#b89a62"></path>
<path d="M88 70 C98 46 124 44 140 34 C156 26 178 26 192 30 C180 36 182 44 186 48 C200 54 204 66 202 76 C188 66 176 66 164 72 C142 84 112 84 92 92 C86 86 86 78 88 70 Z" fill="#d2b77c"></path>
<g fill="none" stroke="#f0dfae" stroke-width="3" stroke-linecap="round"><path d="M96 82 C102 62 122 56 144 42"></path><path d="M112 82 C126 68 146 62 162 40"></path><path d="M136 80 C156 68 166 56 184 36"></path><path d="M166 70 C178 62 188 60 196 66"></path></g>
<g fill="none" stroke="#8a6f43" stroke-width="2" stroke-linecap="round"><path d="M100 94 C118 90 130 84 144 76"></path><path d="M152 88 C166 80 182 80 192 90"></path><path d="M82 110 C80 94 84 80 92 70"></path></g>
<g fill="none" stroke="${v.shade}" stroke-width="3" stroke-linecap="round"><path d="M110 104 Q140 99 170 104"></path><path d="M118 113 Q140 109 162 113"></path></g>
<g fill="${v.cheek}"><circle cx="98" cy="172" r="13"></circle><circle cx="182" cy="172" r="13"></circle></g>
${v.smileEyes ? `<g fill="none" stroke="#3a1f16" stroke-width="6" stroke-linecap="round"><path d="M103 148 Q115 134 127 148"></path><path d="M153 148 Q165 134 177 148"></path></g>` : ''}
${v.openEyes ? `<g><ellipse cx="115" cy="146" rx="13" ry="14" fill="#ffffff"></ellipse><ellipse cx="165" cy="146" rx="13" ry="14" fill="#ffffff"></ellipse><g fill="#2f7fc4"><circle cx="${v.lx}" cy="${v.ly}" r="7"></circle><circle cx="${v.rx}" cy="${v.ly}" r="7"></circle></g><g fill="#14222e"><circle cx="${v.lx}" cy="${v.ly}" r="3"></circle><circle cx="${v.rx}" cy="${v.ly}" r="3"></circle></g></g>` : ''}
${v.lids ? `<g fill="${v.skin}"><path d="M98 126 L132 126 L132 146 L98 134 Z"></path><path d="M182 126 L148 126 L148 146 L182 134 Z"></path></g>` : ''}
<g fill="none" stroke="#7a5a32" stroke-width="9" stroke-linecap="round"><path d="${v.browL}"></path><path d="${v.browR}"></path></g>
${v.mSmile ? `<g><path d="M114 192 Q140 226 166 192 Z" fill="#6d1018"></path><path d="M124 206 Q140 220 156 206 Q140 200 124 206 Z" fill="#e8604a"></path></g>` : ''}
${v.mFlat ? `<path d="M124 206 L156 206" stroke="#3a1f16" stroke-width="5" stroke-linecap="round"></path>` : ''}
${v.mFrown ? `<path d="M120 212 Q140 196 160 212" fill="none" stroke="#3a1f16" stroke-width="5" stroke-linecap="round"></path>` : ''}
${v.furious ? `<g><ellipse cx="140" cy="204" rx="25" ry="17" fill="#4d0a10"></ellipse><path d="M120 194 Q140 186 160 194 L158 199 L122 199 Z" fill="#ffffff"></path><path d="M126 214 Q140 204 154 214 Q140 222 126 214 Z" fill="#e8604a"></path></g>` : ''}
<path d="M134 148 L130 170 Q128 182 140 182 Q152 182 150 170 L146 148" fill="${v.shade}"></path>
<g fill="none" stroke="${v.shade}" stroke-width="3" stroke-linecap="round"><path d="M117 176 Q108 188 108 200"></path><path d="M163 176 Q172 188 172 200"></path></g>
${v.waiting ? `<path d="M44 286 L48 318" fill="none" stroke="#c3cfd2" stroke-width="51" stroke-linecap="round" stroke-linejoin="round"></path><path d="M44 286 L48 318" fill="none" stroke="#ffffff" stroke-width="46" stroke-linecap="round" stroke-linejoin="round"></path><path d="M236 286 L232 318" fill="none" stroke="#c3cfd2" stroke-width="51" stroke-linecap="round" stroke-linejoin="round"></path><path d="M236 286 L232 318" fill="none" stroke="#ffffff" stroke-width="46" stroke-linecap="round" stroke-linejoin="round"></path>` : ''}
${v.working ? `<g><ellipse cx="140" cy="316" rx="66" ry="24" fill="#f6dfae"></ellipse><path d="M84 304 Q140 284 196 304" fill="none" stroke="#fff3d3" stroke-width="7" stroke-linecap="round"></path></g><path d="M44 276 L66 306 L96 306" fill="none" stroke="#c3cfd2" stroke-width="45" stroke-linecap="round" stroke-linejoin="round"></path><path d="M44 276 L66 306 L96 306" fill="none" stroke="#ffffff" stroke-width="40" stroke-linecap="round" stroke-linejoin="round"></path><path d="M236 276 L214 306 L184 306" fill="none" stroke="#c3cfd2" stroke-width="45" stroke-linecap="round" stroke-linejoin="round"></path><path d="M236 276 L214 306 L184 306" fill="none" stroke="#ffffff" stroke-width="40" stroke-linecap="round" stroke-linejoin="round"></path><circle cx="104" cy="304" r="21" fill="${v.skin}"></circle><circle cx="176" cy="304" r="21" fill="${v.skin}"></circle>` : ''}
${v.happy ? `<path d="M44 286 L48 318" fill="none" stroke="#c3cfd2" stroke-width="51" stroke-linecap="round" stroke-linejoin="round"></path><path d="M44 286 L48 318" fill="none" stroke="#ffffff" stroke-width="46" stroke-linecap="round" stroke-linejoin="round"></path><path d="M230 272 L270 252" fill="none" stroke="#c3cfd2" stroke-width="47" stroke-linecap="round" stroke-linejoin="round"></path><path d="M230 272 L270 252" fill="none" stroke="#ffffff" stroke-width="42" stroke-linecap="round" stroke-linejoin="round"></path><g><ellipse cx="272" cy="200" rx="46" ry="42" fill="#c97b2a"></ellipse><ellipse cx="272" cy="199" rx="37" ry="33" fill="#d42a20"></ellipse><ellipse cx="272" cy="198" rx="33" ry="29" fill="#ffd977"></ellipse><g fill="#c22318"><circle cx="258" cy="188" r="7"></circle><circle cx="284" cy="184" r="7"></circle><circle cx="278" cy="209" r="7"></circle><circle cx="256" cy="210" r="6"></circle></g><g fill="#2f7d3a"><path d="M266 196 q8 -8 14 0 q-8 6 -14 0Z"></path><path d="M288 200 q6 -6 11 0 q-6 5 -11 0Z"></path></g></g><circle cx="272" cy="246" r="20" fill="${v.skin}"></circle>` : ''}
${v.suspicious ? `<path d="M44 286 L48 318" fill="none" stroke="#c3cfd2" stroke-width="51" stroke-linecap="round" stroke-linejoin="round"></path><path d="M44 286 L48 318" fill="none" stroke="#ffffff" stroke-width="46" stroke-linecap="round" stroke-linejoin="round"></path><path d="M234 280 L240 306 L196 250" fill="none" stroke="#c3cfd2" stroke-width="41" stroke-linecap="round" stroke-linejoin="round"></path><path d="M234 280 L240 306 L196 250" fill="none" stroke="#ffffff" stroke-width="36" stroke-linecap="round" stroke-linejoin="round"></path><circle cx="190" cy="238" r="19" fill="${v.skin}"></circle><path d="M184 232 L172 220" stroke="${v.skin}" stroke-width="13" stroke-linecap="round"></path>` : ''}
${v.annoyed ? `<path d="M50 284 L74 312 L190 292" fill="none" stroke="#c3cfd2" stroke-width="45" stroke-linecap="round" stroke-linejoin="round"></path><path d="M50 284 L74 312 L190 292" fill="none" stroke="#ffffff" stroke-width="40" stroke-linecap="round" stroke-linejoin="round"></path><path d="M230 284 L206 312 L92 294" fill="none" stroke="#c3cfd2" stroke-width="45" stroke-linecap="round" stroke-linejoin="round"></path><path d="M230 284 L206 312 L92 294" fill="none" stroke="#ffffff" stroke-width="40" stroke-linecap="round" stroke-linejoin="round"></path><circle cx="84" cy="290" r="18" fill="${v.skin}"></circle><circle cx="200" cy="290" r="18" fill="${v.skin}"></circle>` : ''}
${v.furious ? `<path d="M44 280 L4 268 L10 226" fill="none" stroke="#c3cfd2" stroke-width="47" stroke-linecap="round" stroke-linejoin="round"></path><path d="M44 280 L4 268 L10 226" fill="none" stroke="#ffffff" stroke-width="42" stroke-linecap="round" stroke-linejoin="round"></path><circle cx="10" cy="206" r="22" fill="${v.skin}"></circle><path d="M236 280 L276 262 L272 210" fill="none" stroke="#c3cfd2" stroke-width="47" stroke-linecap="round" stroke-linejoin="round"></path><path d="M236 280 L276 262 L272 210" fill="none" stroke="#ffffff" stroke-width="42" stroke-linecap="round" stroke-linejoin="round"></path><g transform="translate(-10 2) rotate(-24 268 172)"><rect x="204" y="166" width="128" height="12" rx="6" fill="#8a5a2b"></rect><rect x="222" y="154" width="92" height="36" rx="12" fill="#d9a05b"></rect><rect x="222" y="172" width="92" height="18" rx="9" fill="#bf8540"></rect></g><circle cx="270" cy="190" r="22" fill="${v.skin}"></circle>` : ''}
</svg>`;
}
