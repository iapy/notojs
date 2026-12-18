## JavaScript API{text-decoration=underline}

Load `client.js` from the **NotoJS** server to expose `window.NotoJS` on a web page.

- Use `NotoJS.exec()` to run JavaScript on the server and work with the output in the browser.
- Use `NotoJS.render()` or `div[data-notojs]` to display notebook output on the page.

The first render loads `notojs.css` and `notojs.js` from the directory containing `client.js`. A page that only calls `exec()` skips both downloads.

### Run JavaScript on the server

`NotoJS.exec(fn, input = null)` extracts the body of a function or arrow function and posts it as JavaScript to the server's base URL. With the script below, the request goes to `POST /notojs/`. No saved notebook is required.

```html
<script src="/notojs/client.js"></script>
<script>
  const prices = [12, 8, 15];
  NotoJS.exec(() => {
    const total = values.reduce((sum, value) => sum + value, 0);
    print(total);
  }, { values: prices })
    .then(output => console.log(output))
    .catch(error => console.error(error.name, error.message));
</script>
```

The browser sends `prices` as a JSON array bound to the server-side constant `values`. The server prints `35`. The promise resolves to the array of output records from the first `notojs.Output` response part, or `[]` if that part is absent. The client leaves the page unchanged.

#### Pass data and load modules

The server runs the extracted body as top-level code. Browser variables, closures and function parameters are unavailable there. Pass data through the optional `input` object. Each key must be a valid JavaScript binding name and each value should be JSON-serializable. Avoid names already declared in the body.

Use `print()` to produce output. A top-level `return` is invalid. An arrow function with an expression body also works.

```js!noplay
const output = await NotoJS.exec(() => print(message), { message: 'Hello' });
```

To import a server module, give it a name in a standalone declaration at the top level of the function body.

```js!noplay
const output = await NotoJS.exec(() => {
  const checks = require('noto:assert');
  checks.assert(() => quantity > 0);
  print(quantity);
}, { quantity: 3 });
```

The client rewrites `const checks = require('noto:assert')` as `import * as checks from 'noto:assert'`. The rewrite requires a single identifier and a literal module name. It skips destructuring, nested declarations and computed module names.

#### Handle execution errors

Invalid input names reject the promise with a `SyntaxError` before the request is sent. When the server reports an error or exception, the promise rejects with an `Error` whose `name` is the response part type. The client preserves the server's message, stack and detail when available. If an unsuccessful HTTP response contains no recognized error in its JSON array, the error message includes the HTTP status.

### Include notebook output

Add the client script to the page and create one or more `div[data-notojs]` elements:

```html
<script src="/notojs/client.js"></script>
<div data-notojs="report"></div>
```

Once the DOM is ready, the client scans the page for `div[data-notojs]` elements. For the example above, it requests the following URL.

```text
/notojs/r/report.notojs
```

The client renders the result into the `div` and logs automatic rendering failures to the browser console. For elements added later, call `NotoJS.render()` directly.

### Execute with text input

If a `div[data-notojs]` contains non-whitespace text and has no child elements, that text is sent to the notebook with a `POST` request.
The text becomes the request body and is available through `self.context`, where `self` is the default `noto:noto` export:

```javascript!noplay
import self from 'noto:noto';
print(self.context);
```

```html
<script src="/notojs/client.js"></script>
<div data-notojs="summarize">
Text to process in the notebook.
</div>
```

In this example, the client posts the text to:

```text
/notojs/r/summarize.notojs
```

After rendering succeeds, the original text node is replaced with the notebook output.

### Run code when rendering is ready

Use `data-notojs-onready` to run JavaScript after automatic rendering completes. The code runs with `this` set to the rendered element.

```html
<div
  data-notojs="report"
  data-notojs-onready="console.log('rendered', this)"
></div>
```

### Center and constrain output width

On the first render, `client.js` checks for `div[data-notojs-style]` and injects this style if it finds a match.

```css
div[data-notojs-style] {
  margin: auto;
  max-width: var(--nj-max-editor-width);
}
```

Example:

```html
<div data-notojs="report" data-notojs-style></div>
```

### Render programmatically

After `client.js` loads, use `NotoJS.render(element, notebook, config)` to render output yourself.

```html
<script src="/notojs/client.js"></script>
<div id="target"></div>

<script>
  NotoJS.render(document.getElementById('target'), 'report');
</script>
```

The method returns a `Promise` resolving to the rendered element:

```js!noplay
NotoJS.render(document.getElementById('target'), 'report')
  .then(el => console.log('rendered', el));
```

#### `NotoJS.render(element, notebook, config)`

Arguments:

- `element` — DOM element that receives rendered notebook output.
- `notebook` — notebook path without the `.notojs` suffix.
- `config` — optional object controlling execution and rendering.

With no request body, the client uses `GET`. A defined `json` value takes precedence over `text`. Values such as `false`, `0` and `null` are sent as JSON using `POST`. An explicit `text: ''` also sends a `POST` with an empty body.

The following fields are optional.

- `text` — sends a `POST` request with this string as the request body.
- `json` — sends a `POST` request with this value serialized as JSON and `Content-Type: application/json`.
- `grid` — optional rendering grid object. Use this to customize where renderer output is inserted instead of using the default NotoJS output grid. The object may define `container(type)`, where `type` is the renderer type string, such as `notojs.Render/chart.js`. Return a DOM element to receive that renderer's output.

Examples:

```js!noplay
await NotoJS.render(target, 'report');
```

```js!noplay
await NotoJS.render(target, 'summarize', {
  text: 'Text to process'
});
```

```js!noplay
await NotoJS.render(target, 'chart', {
  json: {
    title: 'Sales',
    values: [10, 20, 30]
  }
});
```

Custom renderer placement with `grid.container(type)`:

```js!noplay
NotoJS.render(document.querySelector('#Charts'), 'Charts', {
  json: { max: 20 },
  grid: new class {
    container(type) {
      if (type === 'notojs.Render/chart.js') {
        return document
          .querySelector('#Charts')
          .appendChild(document.createElement('div'));
      }
    }
  }
}).then(e => e.style.opacity = 1);
```

In this example, chart renderer output is placed into a newly created `div` inside `#Charts`.
If `container(type)` does not return an element for a renderer type, **NotoJS** falls back to its normal behavior.

### Server and browser requirements

The client derives `:base/` from the URL of `client.js`. Allow `POST :base/` for code execution and `GET` or `POST` to `:base/r/:path` for notebook rendering. Restrict access to the execution endpoint to trusted callers because it runs supplied JavaScript on the server.
If the page is hosted on a different origin, configure the surrounding web server and browser security policy accordingly.

Notebook output may include renderer extensions. The client renderer loads those extension bundles from the same **NotoJS** base URL, so the page must allow those module imports as well.

###### See also
- `doc('topic:api')`
- `doc('topic:api-http')`
- `doc('topic:config')`
- `doc('topic:extensions')`
- `doc('topic:ui')`
