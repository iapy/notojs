import { parse } from './acorn.js';

window.NotoJS = new class {
    #mod = null;
    #css = null;
    #url = null;
    #ready;

    constructor() {
        this.#url = new URL('.', document.currentScript.src).href;
        this.#ready = new Promise(resolve => {
            if (document.readyState === 'loading')
                document.addEventListener('DOMContentLoaded', () => resolve(), { once: true });
            else
                resolve();
        });
        this.#ready.then(() => {
            document.querySelectorAll('div[data-notojs]').forEach(e => {
                const post = !e.children.length && e.firstChild?.nodeType === Node.TEXT_NODE && e.textContent.trim();
                this.render(e, e.dataset.notojs, {
                    text: post ? e.textContent : undefined
                }).then(e => {
                    if(post) e.firstChild.remove();
                    if('notojsOnready' in e.dataset)
                        new Function(e.dataset.notojsOnready).call(e);
                }).catch(error => console.error('NotoJS render failed:', e, error));
            });
        });
    }

    #load() {
        this.#css ??= this.#ready.then(() => new Promise(resolve => {
            this.#style();
            const link = document.createElement('link');
            link.rel = 'stylesheet';
            link.href = `${this.#url}notojs.css`;
            link.onload = () => {
                console.log(`${link.href} - OK`);
                resolve();
            };
            link.onerror = () => {
                console.error(`${link.href} - Failed`);
                resolve();
            };
            document.head.appendChild(link);
        }));
        return this.#mod ??= this.#css.then(async () => {
            const m = await import(`${this.#url}notojs.js`);
            console.log(`${this.#url}notojs.js - OK`);
            return m;
        }).catch(error => {
            this.#mod = null;
            throw error;
        });
    }

    #style() {
        if(document.querySelector('div[data-notojs-style]')) {
            const style = document.createElement('style');
            style.textContent = `div[data-notojs-style]{margin:auto;max-width:var(--nj-max-editor-width);}`;
            document.head.appendChild(style);
        }
    }

    #source(fn) {
        let source = `(${fn.toString()})`;
        const ast = parse(source, { ecmaVersion: 'latest', ranges: true });
        const node = ast.body[0]?.expression;

        if (node?.type !== 'FunctionExpression' && node?.type !== 'ArrowFunctionExpression')
            throw new Error('Unable to extract function body');

        let [start, end] = node.body.range;

        if (node.body.type !== 'BlockStatement')
            return `(${source.slice(start, end)});`;

        for (const stmt of [...node.body.body].reverse()) {
            if (stmt.type !== 'VariableDeclaration') continue;
            if (stmt.declarations.length !== 1) continue;

            const { id, init } = stmt.declarations[0];
            if (
                id.type === 'Identifier' &&
                init?.type === 'CallExpression' &&
                init.callee.type === 'Identifier' &&
                init.callee.name === 'require' &&
                init.arguments.length === 1 &&
                init.arguments[0].type === 'Literal' &&
                typeof init.arguments[0].value === 'string'
            ) {
                const [a, b] = stmt.range;
                const text = `import * as ${id.name} from ${init.arguments[0].raw};`;

                source = source.slice(0, a) + text + source.slice(b);
                end += text.length - (b - a);
            }
        }
        return source.slice(start + 1, end - 1);
    }

    async exec(fn, input = null) {
        let source = this.#source(fn);
        if (input !== null) {
            const bindings = Object.entries(input).map(([key, value]) => {
                if (!/^[$_\p{ID_Start}][$\u200C\u200D\p{ID_Continue}]*$/u.test(key))
                    throw new SyntaxError(`Invalid input identifier: ${key}`);
                return `const ${key} = ${JSON.stringify(value)};`;
            }).join('\n');
            parse(bindings, { ecmaVersion: 'latest', sourceType: 'module' });
            source = `${bindings}\n${source}`;
        }
        const response = await fetch(this.#url, {
            method: 'POST',
            body: source,
        });
        const parts = await response.json();
        const failure = parts.find(({ type, data }) =>
            /Error|Exception/.test(type) || (!response.ok && typeof data?.message === 'string'));
        if (failure) {
            const { type, data } = failure;
            const error = new Error(data?.message ?? type);
            error.name = type;
            if (data?.stack !== undefined) error.stack = data.stack;
            if (data?.detail !== undefined) error.detail = data.detail;
            throw error;
        }
        if (!response.ok) throw new Error(`NotoJS execution failed: HTTP ${response.status}`);
        return parts.find(part => part.type === 'notojs.Output')?.data ?? [];
    }

    async render(el, book, config = {}) {
        const json = config.json !== undefined;
        const body = json ? JSON.stringify(config.json) : config.text;
        const [m, d] = await Promise.all([
            this.#load(),
            fetch(`${this.#url}r/${book}.notojs`, {
                body,
                method: body !== undefined ? 'POST' : 'GET',
                headers: json ? { 'Content-Type': 'application/json' } : undefined
            }).then(r => r.json())
        ]);
        await m.render(el, d, { base: this.#url, grid: config.grid });
        return el;
    }
};
