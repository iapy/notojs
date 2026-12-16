#include <boost/test/unit_test.hpp>
#include <memory.hpp>

#include "test_engine.hpp"

BOOST_FIXTURE_TEST_SUITE(DB, notojs::testing::Fixture)

BOOST_AUTO_TEST_CASE(ExportedClassesAreNotConstructible)
{
    eval(R"JS(
import { assert, throws } from 'noto:assert';
import { Database, System, ErrorLog, HTTPData } from 'noto:db';

for(const [Type, message] of [
    [Database, 'Database: no constructor'],
    [System, 'System: no constructor'],
    [ErrorLog, 'ErrorLog: no constructor'],
    [HTTPData, 'HTTPData: no constructor']
]) {
    assert(throws(() => new Type(), TypeError, message));
    assert(throws(() => new Type('test'), TypeError, message));
    assert(throws(() => new Type(1), TypeError, message));
    assert(throws(() => new Type({}), TypeError, message));
}
    )JS");

    BOOST_TEST(get_error() == std::nullopt);
}

BOOST_AUTO_TEST_CASE(OpenOverloads)
{
    eval(R"JS(
import { assert, throws } from 'noto:assert';
import { open, ErrorLog, HTTPData, System } from 'noto:db';

assert(() => open.length === 1);
assert(() => open('test').length === 1);
assert(() => open('test:a', 'test:b', 'test:c').length === 3);
assert(() => open('sys:errorlog') instanceof ErrorLog);
assert(() => open('sys:httpdata') instanceof HTTPData);
assert(() => open('sys:other') instanceof System);
assert(() => open('var:test') instanceof System);
assert(throws(() => open('test', 1), TypeError, 'No matching function overload found'));
assert(throws(() => open(null), TypeError, 'No matching function overload found'));
assert(throws(() => open('test', 'bad::name'), TypeError, 'No matching function overload found'));
assert(throws(() => open('test', 'sys:errorlog'), TypeError, 'No matching function overload found'));
assert(throws(() => open('sys:errorlog', 'test'), TypeError, 'No matching function overload found'));
assert(throws(() => open('sys:errorlog', 'sys:httpdata'), TypeError, 'No matching function overload found'));
    )JS");

    BOOST_TEST(get_error() == std::nullopt);
}

BOOST_AUTO_TEST_CASE(SDK)
{
    eval(R"JS(
import { assert, throws } from 'noto:assert';
import { open, DBException } from 'noto:db';
import { count } from 'db.so'

const db = open('test:a', 'test:b');

db.rw((a, b) => {
    assert(() => 0 == count(a));
    assert(() => 0 == count(b));

    a.set('a', 'b');
    b.set('b', {x: 1, y: 'foo'});
    b.set('c', {x: 2, y: 'bar'});
});

let tx;
db.ro((a, b) => {
    tx = [a, b]
    assert(() => 1 == count(a));
    assert(() => 2 == count(b));
});

assert(throws(() => count(tx[0]), DBException, 'Transaction was closed'));
assert(throws(() => count(tx[1]), DBException, 'Transaction was closed'));

db.drop();
    )JS");

    BOOST_TEST(get_error() == std::nullopt);
}

BOOST_AUTO_TEST_CASE(CRUD)
{
    eval(R"JS(
import { assert, throws } from 'noto:assert';
import { open, DBException } from 'noto:db';

assert(throws(() => open(), TypeError, 'No matching function overload found'));
assert(throws(() => open(1), TypeError, 'No matching function overload found'));
assert(throws(() => open(''), TypeError, 'No matching function overload found'));
assert(throws(() => open(':'), TypeError, 'No matching function overload found'));
assert(throws(() => open('a::b'), TypeError, 'No matching function overload found'));
assert(throws(() => open('a:b:'), TypeError, 'No matching function overload found'));
assert(throws(() => open('sys:a', 'b'), TypeError, 'No matching function overload found'));

const db = open('test:a', 'test:b');
assert(() => 2 == db.length);

db.rw((a, b) => {
    a.set('a', 'b');
    b.set('b', {x:1, y:'test'});
});

db.ro((a, b) => {
    assert(() => a.has('a'));
    assert(() => 'b' === a.get('a'));
    assert(() => !a.has('b'));
    assert(() => undefined === a.get('b'));
    assert(() => 1 == a.stat.entries);

    assert(() => !b.has('a'));
    assert(() => undefined === b.get('a'));
    assert(() => b.has('b'));
    assert(() => 1 === b.get('b').x);
    assert(() => 'test' === b.get('b').y);
    assert(() => 1 == b.stat.entries);
});

db.rw((a, b) => {
    const removed = a.delete('a');
    const missing = a.delete('a');
    assert(() => removed === true && missing === false);
    b.delete('b');
});

let tx;
db.ro((a, b) => {
    tx = a;
    assert(() => 0 == a.stat.entries);
    assert(() => 0 == b.stat.entries);
});

assert(throws(() => tx.get('a'), DBException, 'Transaction was closed'));
assert(throws(() => db.ro((a) => a.set('a', 'b')), DBException, 'mdb_put'));

assert(throws(() => db.rw((a, b) => {
    a.set('a', 'b');
    b.set('b', 1);
    throw '';
})));

db.ro((a, b) => {
    assert(() => 0 == a.stat.entries);
    assert(() => 0 == b.stat.entries);
});

db.rw((a, b) => {
    const result = a.set(1, 'foo').set(2, null);
    assert(() => result === a);
    b.set(-1, [1,2,3]);
});

db.ro((a, b) => {
    assert(() => a.has(1));
    assert(() => 'foo' == a.get(1));
    assert(() => a.has(2) && a.get(2) === null);
    assert(() => !a.has(3) && a.get(3) === undefined);

    assert(() => b.has(-1));
    assert(() => 1 == b.get(-1)[0]);
    assert(() => 2 == b.get(-1)[1]);
    assert(() => 3 == b.get(-1)[2]);
});

db.drop();
    )JS");

    BOOST_TEST(get_error() == std::nullopt);
}

BOOST_AUTO_TEST_CASE(HandleClear)
{
    eval(R"JS(
import { assert, throws } from 'noto:assert';
import { open, DBException } from 'noto:db';

const db = open('test:a', 'test:b');
let expired;
db.rw((a, b) => {
    a.set(1, 'one').set(2, 'two');
    b.set('keep', 'value');
    expired = a;
});
assert(throws(() => expired.clear(), DBException, 'Transaction was closed'));
assert(throws(() => db.ro(a => a.clear()), DBException));

assert(throws(() => db.rw(a => {
    a.clear();
    assert(() => a.size === 0);
    throw new Error('rollback');
}), Error, 'rollback'));

db.rw((a, b) => {
    assert(() => a.size === 2 && a.get(1) === 'one');
    const result = a.clear();
    assert(() => result === undefined && a.size === 0);
    assert(() => !a.has(1) && a.entries().next().done);
    assert(() => b.get('keep') === 'value');
    a.clear();
    a.set(3, 'three');
});
db.ro((a, b) => {
    assert(() => a.size === 1 && a.get(3) === 'three');
    assert(() => b.get('keep') === 'value');
});
db.drop();
    )JS");

    BOOST_TEST(get_error() == std::nullopt);
}

BOOST_AUTO_TEST_CASE(Iterate)
{
    eval(R"JS(
import { assert, throws } from 'noto:assert';
import { open } from 'noto:db';

function is_same(a1, a2) {
    if(a1.length != a2.length) return false;
    for(let i = 0; i < a1.length; ++i) {
        if(a1[i] instanceof Array && a2[i] instanceof Array) {
            if(!is_same(a1[i], a2[i])) return false;
        }
        else if(a1[i] != a2[i]) return false;
    }
    return true;
};

const db = open('test:a');
db.rw((a) => {
    a.set('a', 'a');
    a.set('b', 'b');
    a.set('c', 'c');
    a.set('d', 'd');
    a.set('e', 'e');
});

let arr = new Array();
db.rw((a) => a.forEach((v, k) => {
    arr.push([k, v]);
    a.set(k, [v]);
}));

assert(() => 5 == arr.length);
assert(() => is_same(['a', 'a'], arr[0]));
assert(() => is_same(['b', 'b'], arr[1]));
assert(() => is_same(['c', 'c'], arr[2]));
assert(() => is_same(['d', 'd'], arr[3]));
assert(() => is_same(['e', 'e'], arr[4]));

arr = db.ro((a) => a.map((v, k) => {
    return k;
}));
assert(() => is_same(['a', 'b', 'c', 'd', 'e'], arr));

arr = new Array();
db.ro((a) => a.forEach((v, k) => {
    arr.push([k, v]);
}));
assert(() => 5 == arr.length);
assert(() => is_same(['a', ['a']], arr[0]));
assert(() => is_same(['b', ['b']], arr[1]));
assert(() => is_same(['c', ['c']], arr[2]));
assert(() => is_same(['d', ['d']], arr[3]));
assert(() => is_same(['e', ['e']], arr[4]));

arr = new Array();
db.ro((a) => a.forEach((v, k) => {
    arr.push([k, v]);
    return false;
}));
assert(() => 5 == arr.length);
assert(() => is_same(['e', ['e']], arr[4]));
assert(() => is_same(['a', ['a']], arr[0]));
assert(() => is_same(['b', ['b']], arr[1]));
assert(() => is_same(['c', ['c']], arr[2]));

assert(throws(() => db.ro(a => {
    a.forEach(() => {
        throw new Error('Dummy');
    });
}), Error, 'Dummy'));

db.drop();

db.rw((a) => {
    a.set(-2, 'a');
    a.set(-1, 'b');
    a.set(0, 'c');
    a.set(1, 'd');
    a.set(2, 'e');
});

arr = new Array();
db.ro((a) => a.forEach((v, k) => {
    arr.push(k);
}));

assert(() => is_same([-2,-1,0,1,2], arr));

arr = db.ro(a => a.map((_, k) => k));
assert(() => is_same([-2,-1,0,1,2], arr));

arr = db.ro(a => Array.from(a)).map(k => k[0]);
assert(() => is_same([-2,-1,0,1,2], arr));

arr = db.ro(a => Array.from(a)).map(k => k[1]);
assert(() => is_same(['a','b','c','d','e'], arr));

db.drop();
    )JS");

    BOOST_TEST(get_error() == std::nullopt);
}

BOOST_AUTO_TEST_CASE(HandleIterators)
{
    eval(R"JS(
import { assert, throws } from 'noto:assert';
import { open, DBException } from 'noto:db';

const db = open('test:a');
const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);
let handle, snapshot;
db.rw(a => {
    assert(() => a.size === 0 && a.entries().next().done);
    assert(() => !Reflect.set(a, 'size', 42));
    a.set(3, 'three');
    a.set(1, 'one');
    a.set(2, 'old');
    a.set(2, {n: 2});
    assert(() => a.size === 3 && a.size === a.stat.entries);
    const pairs = [[1, 'one'], [2, {n: 2}], [3, 'three']];
    assert(() => same([...a.keys()], [1, 2, 3]));
    assert(() => same([...a.values()], ['one', {n: 2}, 'three']));
    assert(() => same([...a.entries()], pairs) && same([...a], pairs));
    assert(() => same([...a.keys([null, 2])], [1, 2]));
    assert(() => same([...a.values([2, null])], [{n: 2}, 'three']));
    assert(() => same([...a.entries([2, 2])], [pairs[1]]));
    assert(() => same([...a.entries([null, null])], pairs));
    assert(() => a.keys([3, 1]).next().done);
    assert(throws(() => a.keys([1]), TypeError));
    assert(throws(() => a.values([{}, null]), TypeError));
    const it = a.keys();
    for(const key of it) {
        assert(() => key === 1);
        break;
    }
    assert(() => same([...it], [2, 3]));
    snapshot = a.entries();
    handle = a;
    a.delete(1);
    assert(() => a.size === 2);
});
assert(() => same([...snapshot], [[1, 'one'], [2, {n: 2}], [3, 'three']]));
assert(throws(() => handle.size, DBException, 'Transaction was closed'));
for(const method of ['keys', 'values', 'entries'])
    assert(throws(() => handle[method](), DBException, 'Transaction was closed'));
db.ro(a => {
    assert(() => a.size === 2 && same([...a.keys()], [2, 3]));
});
db.drop();
    )JS");

    BOOST_TEST(get_error() == std::nullopt);
}

BOOST_AUTO_TEST_CASE(Ranges)
{
    eval(R"JS(
import { assert, throws } from 'noto:assert';
import { open } from 'noto:db';

function is_same(a1, a2) {
    if(a1.length != a2.length) return false;
    for(let i = 0; i < a1.length; ++i) {
        if(a1[i] instanceof Array && a2[i] instanceof Array) {
            if(!is_same(a1[i], a2[i])) return false;
        }
        else if(a1[i] != a2[i]) return false;
    }
    return true;
};

const db = open('test:a');
db.rw((a) => {
    a.set('a', 'a');
    a.set('b', 'b');
    a.set('c', 'c');
    a.set('d', 'd');
    a.set('e', 'e');
});

function range(r) {
    db.ro((a) => a.forEach(r, () => {}));
}

function mrange(r) {
    db.ro((a) => a.map(r, () => {}));
}

assert(throws(() => range([]), TypeError, 'Expecting array of size 2'));
assert(throws(() => range(['a']), TypeError, 'Expecting array of size 2'));
assert(throws(() => range(['a', {}]), TypeError, 'Expecting number, string or null'));
assert(throws(() => range([{}, 'a']), TypeError, 'Expecting number, string or null'));

assert(throws(() => mrange([]), TypeError, 'Expecting array of size 2'));
assert(throws(() => mrange(['a']), TypeError, 'Expecting array of size 2'));
assert(throws(() => mrange(['a', {}]), TypeError, 'Expecting number, string or null'));
assert(throws(() => mrange([{}, 'a']), TypeError, 'Expecting number, string or null'));

let arr = new Array();
db.ro((a) => a.forEach(['b', 'd'], (v, k) => {
    arr.push([k, v]);
}));
assert(() => is_same([['b', 'b'], ['c', 'c'], ['d', 'd']], arr));

arr = new Array();
db.ro((a) => a.forEach(['b', 'd'], (v, k) => {
    arr.push([k, v]);
    return false;
}));
assert(() => is_same([['b', 'b'], ['c', 'c'], ['d', 'd']], arr));

arr = new Array();
db.ro((a) => a.forEach(['d', null], (v, k) => {
    arr.push([k, v]);
}));
assert(() => is_same([['d', 'd'], ['e', 'e']], arr));

arr = new Array();
db.ro((a) => a.forEach([null, 'b'], (v, k) => {
    arr.push([k, v]);
}));
assert(() => is_same([['a', 'a'], ['b', 'b']], arr));

arr = new Array();
db.ro((a) => a.forEach([null, null], (v, k) => {
    arr.push([k, v]);
}));
assert(() => is_same([['a', 'a'], ['b', 'b'], ['c', 'c'], ['d', 'd'], ['e', 'e']], arr));

arr = db.ro((a) => a.map(['d', null], (v, k) => {
    return k;
}));
assert(() => is_same(['d', 'e'], arr));

arr = db.ro((a) => a.map(['b', 'd'], (v, k) => {
    return k;
}));
assert(() => is_same(['b', 'c', 'd'], arr));

arr = db.ro((a) => a.map([null, 'b'], (v, k) => {
    return k;
}));
assert(() => is_same(['a', 'b'], arr));

arr = db.ro((a) => a.map([null, null], (v, k) => {
    return k;
}));
assert(() => is_same(['a', 'b', 'c', 'd', 'e'], arr));

assert(throws(() => db.ro(a => {
    a.forEach(['a', null], () => {
        throw new Error('Dummy');
    });
}), Error, 'Dummy'));

assert(throws(() => db.ro(a => {
    a.map(['a', null], (_, k) => {
        if(k == 'b') throw new Error('Dummy');
        return k;
    });
}), Error, 'Dummy'));

db.drop();

db.rw((a) => {
    a.set(-2, 'a');
    a.set(-1, 'b');
    a.set(0, 'c');
    a.set(1, 'd');
    a.set(2, 'e');
});

db.ro(a => {
    assert(() => a.each === undefined && a.del === undefined);
    for(const bounds of [[], [[0, 1]]]) {
        const keys = bounds.length ? [0, 1] : [-2, -1, 0, 1, 2];
        const seen = [];
        function visit(v, k, h) {
            assert(() => h === a && this === seen && v === a.get(k));
            this.push(k);
            return false;
        }
        const result = a.forEach(...bounds, visit, seen);
        assert(() => result === undefined && is_same(keys, seen));
        seen.length = 0;
        const mapped = a.map(...bounds, visit, seen);
        assert(() => is_same(keys, seen) && is_same(keys.map(() => false), mapped));
        const reduced = a.reduce(...bounds, (acc, v, k, h) => {
            assert(() => h === a && v === a.get(k));
            if(k === keys[0]) return false;
            return acc === false ? [k] : acc.concat(k);
        }, null);
        assert(() => is_same(keys.slice(1), reduced));
    }
});

arr = db.ro(a => a.map([0,1], (_, k) => k));
assert(() => is_same([0,1], arr));

arr = db.ro(a => a.map([-1, 1], v => v));
assert(() => is_same(['b', 'c', 'd'], arr));

arr = db.ro(a => a.map([0,null], (_, k) => k));
assert(() => is_same([0,1,2], arr));

arr = db.ro(a => a.map([null, 1], v => v));
assert(() => is_same(['a', 'b', 'c', 'd'], arr));

db.drop();
    )JS");

    BOOST_TEST(get_error() == std::nullopt);
}

BOOST_AUTO_TEST_CASE(Reduce)
{
    eval(R"JS(
import { assert, throws } from 'noto:assert';
import { open } from 'noto:db';

function is_same(a1, a2) {
    if(a1.length != a2.length) return false;
    for(let i = 0; i < a1.length; ++i) {
        if(a1[i] instanceof Array && a2[i] instanceof Array) {
            if(!is_same(a1[i], a2[i])) return false;
        }
        else if(a1[i] != a2[i]) return false;
    }
    return true;
};

const db = open('test:a');
db.rw(d => {
    d.set(-3, 'a');
    d.set(-2, 'b');
    d.set(-1, 'c');
    d.set( 0, 'd');
    d.set( 1, 'e');
    d.set( 2, 'f');
    d.set( 3, 'g');
});

let arr;
arr = db.ro(d => d.reduce((acc, _, k) => {
    acc.push(k);
    return acc;
}, []));
assert(() => is_same([-3,-2,-1,0,1,2,3], arr));

arr = db.ro(d => d.reduce((acc, v) => {
    acc.push(v);
    return acc;
}, []));
assert(() => is_same(['a','b','c','d','e','f','g'], arr));

arr = db.ro(d => d.reduce([0, null], (acc, _, k) => {
    acc.push(k);
    return acc;
}, []));
assert(() => is_same([0,1,2,3], arr));

arr = db.ro(d => d.reduce([null, 0], (acc, _, k) => {
    acc.push(k);
    return acc;
}, []));
assert(() => is_same([-3,-2,-1,0], arr));

arr = db.ro(d => d.reduce([-1,1], (acc, _, k) => {
    acc.push(k);
    return acc;
}, []));
assert(() => is_same([-1,0,1], arr));

db.drop();

db.rw((a) => {
    a.set('a', 'a');
    a.set('b', 'b');
    a.set('c', 'c');
    a.set('d', 'd');
    a.set('e', 'e');
});

arr = db.ro(d => d.reduce((acc, _, k) => {
    acc.push(k);
    return acc;
}, []));
assert(() => is_same(['a','b','c','d','e'], arr));

arr = db.ro(d => d.reduce(['b','d'], (acc, _, k) => {
    acc.push(k);
    return acc;
}, []));
assert(() => is_same(['b','c','d'], arr));

arr = db.ro(d => d.reduce(['b',null], (acc, _, k) => {
    acc.push(k);
    return acc;
}, []));
assert(() => is_same(['b','c','d','e'], arr));

arr = db.ro(d => d.reduce([null,'c'], (acc, _, k) => {
    acc.push(k);
    return acc;
}, []));
assert(() => is_same(['a','b','c'], arr));

arr = db.ro(d => d.reduce((acc, _, k) => null, 0));
assert(() => null == arr);

db.drop();
    )JS");

    BOOST_TEST(get_error() == std::nullopt);
}

BOOST_AUTO_TEST_CASE(CustomHandler)
{
    eval(R"JS(
import { assert, throws } from 'noto:assert';
import { open, DBException } from 'noto:db';

const database = open('var:test:database');
assert(() => 1 === database.length);

let escaped;
database.rw(handle => {
    escaped = handle;
    assert(() => 0 === handle.count);
    assert(() => null === handle.get('key'));
    handle.put('key', 'value');
    assert(() => 1 === handle.count);
    assert(() => 'value' === handle.get('key'));
});

database.ro(handle => {
    assert(() => 1 === handle.count);
    assert(() => 'value' === handle.get('key'));
});

assert(throws(
    () => escaped.get('key'),
    DBException,
    'Transaction was closed'
));

assert(throws(() => database.rw(handle => {
    handle.put('rollback', 'value');
    throw new Error('rollback');
}), Error, 'rollback'));

database.ro(handle => {
    assert(() => null === handle.get('rollback'));
});
    )JS");

    BOOST_TEST(get_error() == std::nullopt);
}

BOOST_AUTO_TEST_SUITE_END()
