const assert = require('assert');
const fs = require('fs');
const path = require('path');
const vsctm = require('vscode-textmate');
const oniguruma = require('vscode-oniguruma');

const grammarPath = path.join(__dirname, '..', 'syntaxes', 'helio.tmLanguage.json');
const wasmPath = path.join(path.dirname(require.resolve('vscode-oniguruma')), 'onig.wasm');

let checks = 0;

function equal(actual, expected, message) {
  assert.deepStrictEqual(actual, expected, message);
  checks += 1;
}

function contains(scopes, expected, message) {
  assert.ok(scopes.includes(expected), `${message}: expected ${expected} in ${scopes.join(', ')}`);
  checks += 1;
}

function scopesAt(tokens, line, needle, occurrence = 0) {
  let index = -1;
  for (let i = 0; i <= occurrence; i += 1) {
    index = line.indexOf(needle, index + 1);
  }
  assert.ok(index !== -1, `missing ${needle}`);
  const token = tokens.find((candidate) => candidate.startIndex <= index && index < candidate.endIndex);
  assert.ok(token, `no token at ${needle}`);
  return token.scopes.filter((scope) => scope !== 'source.helio');
}

async function loadGrammar() {
  await oniguruma.loadWASM(fs.readFileSync(wasmPath).buffer);
  const registry = new vsctm.Registry({
    onigLib: Promise.resolve({
      createOnigScanner(patterns) { return new oniguruma.OnigScanner(patterns); },
      createOnigString(source) { return new oniguruma.OnigString(source); }
    }),
    loadGrammar(scopeName) {
      if (scopeName !== 'source.helio') return null;
      return vsctm.parseRawGrammar(fs.readFileSync(grammarPath, 'utf8'), grammarPath);
    }
  });
  const grammar = await registry.loadGrammar('source.helio');
  assert.ok(grammar, 'failed to load source.helio grammar');
  return grammar;
}

function tokenize(grammar, source) {
  const lines = source.split('\n');
  const result = [];
  let ruleStack = vsctm.INITIAL;
  for (const line of lines) {
    const tokenized = grammar.tokenizeLine(line, ruleStack);
    result.push({ line, tokens: tokenized.tokens });
    ruleStack = tokenized.ruleStack;
  }
  return result;
}

function scopesIn(grammar, source, needle, occurrence = 0) {
  const lines = tokenize(grammar, source);
  const line = lines.find((candidate) => candidate.line.includes(needle));
  assert.ok(line, `missing line containing ${needle}`);
  return scopesAt(line.tokens, line.line, needle, occurrence);
}

async function main() {
  const grammar = await loadGrammar();

  for (const [mode, binding] of [['read', 'input'], ['write', 'output'], ['append', 'log']]) {
    const source = `val opened = stream ${mode} path as ${binding} { ... };`;
    contains(scopesIn(grammar, source, 'stream'), 'keyword.control.helio', `${mode} stream keyword`);
    contains(scopesIn(grammar, source, mode), 'keyword.control.helio', `${mode} mode keyword`);
    contains(scopesIn(grammar, source, 'as'), 'keyword.control.helio', `${mode} as separator`);
    equal(scopesIn(grammar, source, binding), ['variable.other.binding.helio'],
      `${mode} scope binding`);
    equal(scopesIn(grammar, source, 'path'), [], `${mode} path expression remains an ordinary name`);
  }

  const pathExpressions = [
    'val opened = stream read "/tmp/a as b" as input { ... };',
    'val opened = stream read process.arg_at(0) as input { ... };',
    'val opened = stream read path /* as ignored */ as input { ... };',
    'val opened = stream read (if ready { "a" } else { "b" }) as input { ... };'
  ];
  for (const source of pathExpressions) {
    contains(scopesIn(grammar, source, 'read'), 'keyword.control.helio', 'path expression mode');
    contains(scopesIn(grammar, source, 'as', source.match(/\bas\b/g).length - 1),
      'keyword.control.helio', 'path expression separator');
    contains(scopesIn(grammar, source, 'input'), 'variable.other.binding.helio',
      'path expression binding');
  }

  const multiline = 'val opened = stream write\n    path\n    as output\n{ ... };';
  contains(scopesIn(grammar, multiline, 'write'), 'keyword.control.helio', 'multiline mode');
  contains(scopesIn(grammar, multiline, 'as'), 'keyword.control.helio', 'multiline separator');
  contains(scopesIn(grammar, multiline, 'output'), 'variable.other.binding.helio',
    'multiline binding');

  const splitMode = 'val opened = stream\n    read path as input { ... };';
  contains(scopesIn(grammar, splitMode, 'read'), 'keyword.control.helio', 'mode after newline');
  contains(scopesIn(grammar, splitMode, 'as'), 'keyword.control.helio', 'separator after newline');
  const commentedMode = 'val opened = stream /* why */ append path as output { ... };';
  contains(scopesIn(grammar, commentedMode, 'append'), 'keyword.control.helio',
    'mode after comment');
  contains(scopesIn(grammar, commentedMode, 'output'), 'variable.other.binding.helio',
    'binding after commented mode');

  const ordinaryNames = 'val read = 1; val write = 2; val append = 3; val as = 4;';
  for (const name of ['read', 'write', 'append', 'as']) {
    equal(scopesIn(grammar, ordinaryNames, name), [], `${name} remains an ordinary identifier`);
  }

  equal(scopesIn(grammar, 'val x = path as input;', 'as'), [], 'as outside a stream scope');
  equal(scopesIn(grammar, 'val x = path as input;', 'input'), [], 'input outside a stream scope');
  equal(scopesIn(grammar, 'val x = path as input;', 'path'), [], 'path outside a stream scope');

  contains(scopesIn(grammar, '// stream read path as input', 'as'),
    'comment.line.double-slash.helio', 'comment contains stream header');
  contains(scopesIn(grammar, 'val s = "stream read path as input";', 'as'),
    'string.quoted.double.helio', 'string contains stream header');
  contains(scopesIn(grammar, 'val s = "stream read path as input";', 'read'),
    'string.quoted.double.helio', 'string contains stream mode');

  const invalidMode = 'stream path read as input { }';
  equal(scopesIn(grammar, invalidMode, 'read'), [], 'mode not immediately after stream');
  equal(scopesIn(grammar, invalidMode, 'as'), [], 'as without a stream mode');
  const delayedPath = 'stream\n    path read as input { }';
  equal(scopesIn(grammar, delayedPath, 'read'), [], 'mode spelling in stream path');
  equal(scopesIn(grammar, delayedPath, 'as'), [], 'as without a stream mode after newline');

  contains(scopesIn(grammar, 'val x = read(path);', 'read'),
    'entity.name.function.call.helio', 'read as an ordinary function call');
  contains(scopesIn(grammar, 'func as(read: int) -> int { read; }', 'as'),
    'entity.name.function.helio', 'as as an ordinary function name');
  equal(scopesIn(grammar, 'val opened = stream read path as read { };', 'read', 1),
    ['variable.other.binding.helio'], 'keyword-spelled stream binding');
  equal(scopesIn(grammar, 'stream read path as input { val as = 1; val read = 2; };', 'read', 1),
    [], 'mode spelling in stream body');

  const enumDecl = 'pub enum Mode { read, write }';
  contains(scopesIn(grammar, enumDecl, 'enum'), 'storage.type.enum.helio', 'enum declaration keyword');
  contains(scopesIn(grammar, enumDecl, 'Mode'), 'entity.name.type.enum.helio', 'enum declaration name');
  const enumUse = 'func pick(mode: Mode) -> int { match mode { Mode.read { 1; } Mode.write { 2; } }; }';
  contains(scopesIn(grammar, enumUse, 'Mode', 0), 'support.type.struct.helio', 'enum type in parameter');
  contains(scopesIn(grammar, enumUse, 'read'), 'constant.language.enum.helio', 'enum case in expression');
  contains(scopesIn(grammar, enumUse, 'write'), 'constant.language.enum.helio', 'enum case in match arm');

  const annotation = '@uses console, filesystem, process, clock\nfunc main() { }';
  contains(scopesIn(grammar, annotation, '@'), 'punctuation.definition.annotation.helio',
    '@uses annotation punctuation');
  contains(scopesIn(grammar, annotation, 'uses'), 'storage.type.annotation.helio',
    '@uses annotation keyword');
  for (const effect of ['console', 'filesystem', 'process', 'clock']) {
    equal(scopesIn(grammar, annotation, effect), ['support.type.effect.helio'],
      `@uses ${effect} effect name`);
  }
  equal(scopesIn(grammar, annotation, ','), ['punctuation.separator.helio'],
    'effect list comma');

  const provides = '@provides process\npub native func source();';
  contains(scopesIn(grammar, provides, 'provides'), 'storage.type.annotation.helio',
    '@provides annotation keyword');
  equal(scopesIn(grammar, provides, 'process'), ['support.type.effect.helio'],
    '@provides effect name');
  contains(scopesIn(grammar, provides, 'pub'), 'storage.type.helio',
    'pub modifier after @provides');
  contains(scopesIn(grammar, provides, 'native'), 'storage.type.helio',
    'native modifier after @provides');
  contains(scopesIn(grammar, provides, 'func'), 'storage.type.function.helio',
    'func declaration after @provides modifiers');

  const combined = '@uses console\n@provides filesystem\npub func wrapper() { }';
  contains(scopesIn(grammar, combined, 'uses'), 'storage.type.annotation.helio',
    'combined @uses annotation');
  contains(scopesIn(grammar, combined, 'provides'), 'storage.type.annotation.helio',
    'combined @provides annotation');
  equal(scopesIn(grammar, combined, 'console'), ['support.type.effect.helio'],
    'combined @uses effect');
  equal(scopesIn(grammar, combined, 'filesystem'), ['support.type.effect.helio'],
    'combined @provides effect');
  contains(scopesIn(grammar, combined, 'pub'), 'storage.type.helio',
    'pub modifier after combined annotations');

  const inline = '@uses console,filesystem @provides clock pub native func source();';
  contains(scopesIn(grammar, inline, 'uses'), 'storage.type.annotation.helio',
    'inline @uses annotation');
  contains(scopesIn(grammar, inline, 'provides'), 'storage.type.annotation.helio',
    'inline @provides annotation');
  for (const effect of ['console', 'filesystem', 'clock']) {
    equal(scopesIn(grammar, inline, effect), ['support.type.effect.helio'],
      `inline ${effect} effect name`);
  }
  contains(scopesIn(grammar, inline, 'pub'), 'storage.type.helio',
    'inline pub modifier');
  contains(scopesIn(grammar, inline, 'native'), 'storage.type.helio',
    'inline native modifier');

  const annotationMultiline = '@uses console, /* why */\n    filesystem, // note\n    process\nfunc main() { }';
  equal(scopesIn(grammar, annotationMultiline, 'console'), ['support.type.effect.helio'],
    'multiline annotation first effect');
  equal(scopesIn(grammar, annotationMultiline, 'filesystem'), ['support.type.effect.helio'],
    'multiline annotation continued effect');
  equal(scopesIn(grammar, annotationMultiline, 'process'), ['support.type.effect.helio'],
    'multiline annotation final effect');
  contains(scopesIn(grammar, annotationMultiline, 'why'), 'comment.block.helio',
    'block comment inside annotation');
  contains(scopesIn(grammar, annotationMultiline, 'note'), 'comment.line.double-slash.helio',
    'line comment inside annotation');
  contains(scopesIn(grammar, annotationMultiline, 'func'), 'storage.type.function.helio',
    'declaration after multiline annotation');

  const annotationNames = 'val uses = 1; val provides = 2; val console = 3; val filesystem = 4; val process = 5; val clock = 6;';
  for (const name of ['uses', 'provides', 'console', 'filesystem', 'process', 'clock']) {
    equal(scopesIn(grammar, annotationNames, name), [],
      `${name} remains an ordinary identifier`);
  }

  const declarationNames = '@uses console\nfunc filesystem() { val process = 1; }';
  contains(scopesIn(grammar, declarationNames, 'filesystem'), 'entity.name.function.helio',
    'effect name remains a normal function name');
  equal(scopesIn(grammar, declarationNames, 'process'), [],
    'effect name remains a normal binding name after an annotation');

  const unknownAnnotation = '@effect console\nfunc main() { }';
  equal(scopesIn(grammar, unknownAnnotation, 'effect'), [],
    'unknown annotation label is not highlighted');
  equal(scopesIn(grammar, unknownAnnotation, 'console'), [],
    'effect name after unknown annotation remains ordinary');

  const partial = '@uses\nfunc main() { }';
  contains(scopesIn(grammar, partial, 'uses'), 'storage.type.annotation.helio',
    'partial @uses annotation keyword');
  contains(scopesIn(grammar, partial, 'func'), 'storage.type.function.helio',
    'declaration after partial @uses');

  const trailingComma = '@uses console,\nfunc main() { }';
  equal(scopesIn(grammar, trailingComma, 'console'), ['support.type.effect.helio'],
    'effect before trailing comma');
  equal(scopesIn(grammar, trailingComma, ','), ['punctuation.separator.helio'],
    'trailing comma punctuation');
  contains(scopesIn(grammar, trailingComma, 'func'), 'storage.type.function.helio',
    'declaration after trailing comma');

  const unknownEffect = '@uses network\nfunc main() { }';
  contains(scopesIn(grammar, unknownEffect, 'uses'), 'storage.type.annotation.helio',
    'annotation with unknown effect keyword');
  equal(scopesIn(grammar, unknownEffect, 'network'), [],
    'unknown effect name remains ordinary');
  contains(scopesIn(grammar, unknownEffect, 'func'), 'storage.type.function.helio',
    'declaration after unknown effect name');

  const annotationInComment = '// @uses console, filesystem';
  contains(scopesIn(grammar, annotationInComment, '@'), 'comment.line.double-slash.helio',
    'annotation in line comment');
  equal(scopesIn(grammar, annotationInComment, 'console'), ['comment.line.double-slash.helio'],
    'effect name in line comment');
  const annotationInBlockComment = '/* @provides process */';
  equal(scopesIn(grammar, annotationInBlockComment, 'process'), ['comment.block.helio'],
    'effect name in block comment');
  const annotationInString = 'val s = "@uses console";';
  equal(scopesIn(grammar, annotationInString, 'console'), ['string.quoted.double.helio'],
    'effect name in string');

  const structAfterAnnotation = '@uses console\nstruct S { x: int }';
  contains(scopesIn(grammar, structAfterAnnotation, 'struct'), 'storage.type.struct.helio',
    'struct keyword after annotation');
  equal(scopesIn(grammar, structAfterAnnotation, 'S'), ['entity.name.type.struct.helio'],
    'struct name after annotation');

  contains(scopesIn(grammar, 'import map;', 'map'), 'entity.name.namespace.helio',
    'map import module name');
  contains(scopesIn(grammar, 'var counts: map[string, int] = map.new();', 'map'),
    'support.type.tagged.helio', 'map type annotation');
  contains(scopesIn(grammar, 'map.set(counts, "a", 1);', 'set'),
    'support.function.helio', 'map qualified operation');

  contains(scopesIn(grammar, 'import set;', 'set'), 'entity.name.namespace.helio',
    'set import module name');
  contains(scopesIn(grammar, 'var tags: set[string] = set.new();', 'set'),
    'support.type.tagged.helio', 'set type annotation');
  contains(scopesIn(grammar, 'set.add(tags, "a");', 'add'),
    'support.function.helio', 'set qualified operation');

  console.log(`ok - ${checks} editor syntax assertions`);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
