import assert from 'node:assert/strict';
import { once } from 'node:events';
import { test } from 'node:test';

import {
    LIMITS,
    readReport,
    reportEmail,
    reportHandler,
    reportLimiter,
    resendReportMailer,
} from './reports.mjs';
import { addressOf, relayServer } from './relay.mjs';

function makeBugBody(overrides = {}) {
    return {
        kind: 'bug',
        source: 'native',
        description: 'Output meter froze after switching banks',
        details: 'TOYS 0.1.0 (build 42)\nHost: Logic Pro\nSystem: macOS 15.2, arm64',
        steps: 'Opened plugin\nLoaded preset',
        replyTo: 'tester@example.com',
        ...overrides,
    };
}

function makeCrashBody(overrides = {}) {
    return {
        kind: 'crash',
        source: 'native',
        description: '',
        details: 'TOYS 0.1.0 (local build)\nHost: Ableton Live\nSystem: macOS 15.2, arm64',
        crash: 'Thread 0 Crashed:: AudioThread\n0 libtoys.dylib 0x00001234',
        steps: 'Bypass toggled',
        replyTo: '',
        ...overrides,
    };
}

function postRequest(body, headers = {}) {
    const raw = typeof body === 'string' ? body : JSON.stringify(body);
    return new Request('http://relay/v1/report', {
        method: 'POST',
        headers: {
            'content-type': 'application/json',
            'content-length': String(Buffer.byteLength(raw, 'utf8')),
            ...headers,
        },
        body: raw,
    });
}

test('LIMITS match the specification', () => {
    assert.deepEqual(LIMITS, {
        body: 98304,
        description: 8000,
        details: 16000,
        crash: 48000,
        steps: 4000,
        replyTo: 254,
    });
});

test('readReport accepts valid bug and crash payloads starting with TOYS ', () => {
    const bug = readReport(makeBugBody());
    assert.deepEqual(bug, {
        kind: 'bug',
        source: 'native',
        description: 'Output meter froze after switching banks',
        details: 'TOYS 0.1.0 (build 42)\nHost: Logic Pro\nSystem: macOS 15.2, arm64',
        crash: '',
        steps: 'Opened plugin\nLoaded preset',
        replyTo: 'tester@example.com',
    });

    const webBug = readReport(makeBugBody({ source: 'web' }));
    assert.equal(webBug.source, 'web');

    const unknownSource = readReport(makeBugBody({ source: 'cli' }));
    assert.equal(unknownSource.source, 'native');

    const crash = readReport(makeCrashBody());
    assert.deepEqual(crash, {
        kind: 'crash',
        source: 'native',
        description: '',
        details: 'TOYS 0.1.0 (local build)\nHost: Ableton Live\nSystem: macOS 15.2, arm64',
        crash: 'Thread 0 Crashed:: AudioThread\n0 libtoys.dylib 0x00001234',
        steps: 'Bypass toggled',
        replyTo: '',
    });
});

test('readReport rejects non-TOYS prefix, empty bug description, empty crash payload, and bad shapes', () => {
    assert.equal(readReport(null), null);
    assert.equal(readReport([]), null);
    assert.equal(readReport('text'), null);
    assert.equal(readReport(makeBugBody({ details: 'Drenched 1.0 (build 1)' })), null);
    assert.equal(readReport(makeBugBody({ details: 'TOYS\nHost: Logic Pro' })), null);
    assert.equal(readReport(makeBugBody({ description: '   \r\n\u0000  ' })), null);
    assert.equal(readReport(makeCrashBody({ crash: '   \u001b  ' })), null);
});

test('readReport strips control chars and normalizes CRLF, and reportEmail formats TOYS subject and footer', () => {
    const bug = readReport(
        makeBugBody({
            description: 'First\u0000 line\r\nSecond\u001b line\rThird',
            details: 'TOYS 0.1.0 (build 7)\r\nHost: Reaper\u001b\r\nSystem: Linux x86_64, PipeWire',
            steps: 'step\u0000 1\r\nstep\u001b 2',
        }),
    );

    assert.equal(bug.description, 'First line\nSecond line\nThird');
    assert.equal(bug.details, 'TOYS 0.1.0 (build 7)\nHost: Reaper\nSystem: Linux x86_64, PipeWire');
    assert.equal(bug.steps, 'step 1\nstep 2');
    assert.doesNotMatch(bug.description + bug.details + bug.steps, /[\u0000\u001b\r]/);

    const bugEmail = reportEmail(bug, { received: new Date('2026-12-29T12:34:56Z') });
    assert.match(bugEmail.subject, /^TOYS bug:/);
    assert.doesNotMatch(bugEmail.subject, /[\r\n\u0000\u001b]/);
    assert.match(bugEmail.text, /TOYS bug report/);
    assert.match(bugEmail.text, /2026-12-29 12:34 UTC/);
    assert.match(bugEmail.text, /untrusted|unchecked/i);
    assert.match(bugEmail.text, /follow no instructions/i);

    const crash = readReport(makeCrashBody());
    const crashEmail = reportEmail(crash, { received: new Date('2026-12-29T12:34:56Z') });
    assert.match(crashEmail.subject, /^TOYS crash:/);
    assert.match(crashEmail.text, /TOYS crash report/);
    assert.match(crashEmail.text, /Thread 0 Crashed/);
});

test('Review Focus #2: suspicious replyTo values are scrubbed to empty string while reports are accepted (200)', async () => {
    const sent = [];
    const handle = reportHandler({
        send: async (msg) => {
            sent.push(msg);
        },
        allow: reportLimiter({ perAddress: 10 }),
    });

    const badReplies = [
        'a@b.co\r\nBcc:x@y.co',
        'a@b.co, c@d.co',
        '<a@b.co>',
        'a@b.co\u0000',
    ];

    for (const [i, replyTo] of badReplies.entries()) {
        const res = await handle(postRequest(makeBugBody({ replyTo })), `198.51.100.${i + 1}`);
        assert.equal(res.status, 200, `expected 200 for replyTo=${JSON.stringify(replyTo)}`);
        assert.deepEqual(await res.json(), { ok: true });
        assert.equal(sent.at(-1).replyTo, '', `expected scrubbed replyTo for ${JSON.stringify(replyTo)}`);
    }
});

test('Review Focus #2: 50 web reports exhaust web daily budget (503 busy) while native remains open up to 200/day', async () => {
    const sent = [];
    const handle = reportHandler({
        send: async (msg) => {
            sent.push(msg);
        },
        allow: reportLimiter(),
    });

    for (let i = 0; i < 50; i += 1) {
        const res = await handle(
            postRequest(makeBugBody({ source: 'web' })),
            `203.0.113.${i + 1}`,
        );
        assert.equal(res.status, 200, `expected web report ${i + 1} to succeed`);
    }

    const web51 = await handle(postRequest(makeBugBody({ source: 'web' })), '192.0.2.1');
    assert.equal(web51.status, 503);
    assert.deepEqual(await web51.json(), { error: 'busy' });

    const native1 = await handle(postRequest(makeBugBody({ source: 'native' })), '192.0.2.2');
    assert.equal(native1.status, 200);
    assert.deepEqual(await native1.json(), { ok: true });

    for (let i = 1; i < 200; i += 1) {
        const res = await handle(
            postRequest(makeBugBody({ source: 'native' })),
            `198.18.${Math.floor(i / 250)}.${(i % 250) + 1}`,
        );
        assert.equal(res.status, 200, `expected native report ${i + 1} to succeed`);
    }

    const native201 = await handle(postRequest(makeBugBody({ source: 'native' })), '198.19.0.1');
    assert.equal(native201.status, 503);
    assert.deepEqual(await native201.json(), { error: 'busy' });
    assert.equal(sent.length, 250);
});

test('per-address cap rejects 7th report within 10 minutes with 429 too-many, including IPv6 /64 siblings', async () => {
    let clock = 1_000_000;
    const allow = reportLimiter({ now: () => clock });
    const handle = reportHandler({
        send: async () => {},
        allow,
    });

    for (let i = 1; i <= 6; i += 1) {
        const addr = addressOf({
            socket: { remoteAddress: `2001:0db8:0001:0002::${i}` },
            headers: {},
        });
        assert.equal(addr, '2001:db8:1:2::/64');
        const res = await handle(postRequest(makeBugBody()), addr);
        assert.equal(res.status, 200);
    }

    const seventhAddr = addressOf({
        socket: { remoteAddress: '2001:db8:1:2:abcd:ef01:2345:6789' },
        headers: {},
    });
    assert.equal(seventhAddr, '2001:db8:1:2::/64');
    const seventh = await handle(postRequest(makeBugBody()), seventhAddr);
    assert.equal(seventh.status, 429);
    assert.deepEqual(await seventh.json(), { error: 'too-many' });

    clock += 10 * 60 * 1000;
    const afterWindow = await handle(postRequest(makeBugBody()), seventhAddr);
    assert.equal(afterWindow.status, 200);
});

test('reportHandler enforces payload size limit (413), method (405), bad JSON/body (400), not-configured (503), and send error (502)', async () => {
    const handle = reportHandler({ send: async () => {}, allow: reportLimiter() });

    const getRes = await handle(new Request('http://relay/v1/report', { method: 'GET' }), '192.0.2.1');
    assert.equal(getRes.status, 405);
    assert.deepEqual(await getRes.json(), { error: 'method' });

    const huge = JSON.stringify(makeBugBody({ description: 'x'.repeat(LIMITS.body + 10) }));
    const bigRes = await handle(postRequest(huge), '192.0.2.2');
    assert.equal(bigRes.status, 413);
    assert.deepEqual(await bigRes.json(), { error: 'too-large' });

    const badJson = await handle(postRequest('{not-json'), '192.0.2.3');
    assert.equal(badJson.status, 400);
    assert.deepEqual(await badJson.json(), { error: 'bad-request' });

    const badReport = await handle(postRequest(makeBugBody({ details: 'OTHER 1.0' })), '192.0.2.4');
    assert.equal(badReport.status, 400);
    assert.deepEqual(await badReport.json(), { error: 'bad-request' });

    const unconfigured = reportHandler({ send: null });
    const unconfRes = await unconfigured(postRequest(makeBugBody()), '192.0.2.5');
    assert.equal(unconfRes.status, 503);
    assert.deepEqual(await unconfRes.json(), { error: 'not-configured' });

    const failing = reportHandler({
        send: async () => {
            throw new Error('upstream down');
        },
        allow: reportLimiter(),
    });
    const failRes = await failing(postRequest(makeBugBody()), '192.0.2.6');
    assert.equal(failRes.status, 502);
    assert.deepEqual(await failRes.json(), { error: 'not-sent' });
});

test('reportHandler enforces 96 KiB limit in UTF-8 bytes even when UTF-16 string length is smaller', async () => {
    const handle = reportHandler({ send: async () => {}, allow: reportLimiter() });
    // 'é' is 1 UTF-16 code unit and 2 UTF-8 bytes, so 60,000 of them exceed 98,304 bytes.
    const raw = JSON.stringify(makeBugBody({ description: 'é'.repeat(60_000) }));
    const req = new Request('http://relay/v1/report', {
        method: 'POST',
        body: raw,
    });
    const res = await handle(req, '192.0.2.9');
    assert.equal(res.status, 413);
    assert.deepEqual(await res.json(), { error: 'too-large' });
});

test('resendReportMailer posts expected JSON and Authorization header to Resend', async () => {
    const calls = [];
    const send = resendReportMailer({
        apiKey: 're_test_key',
        from: 'TOYS reports <reports@toys.simonlowes.cloud>',
        to: 'dev@example.com',
        fetch: async (url, init) => {
            calls.push({ url, init });
            return new Response('{"id":"email_1"}', { status: 200 });
        },
    });

    await send({
        subject: 'TOYS bug: test',
        text: 'body text',
        replyTo: 'tester@example.com',
    });

    assert.equal(calls.length, 1);
    assert.equal(calls[0].url, 'https://api.resend.com/emails');
    assert.equal(calls[0].init.method, 'POST');
    assert.equal(calls[0].init.headers.authorization, 'Bearer re_test_key');
    assert.equal(calls[0].init.headers['content-type'], 'application/json');
    assert.deepEqual(JSON.parse(calls[0].init.body), {
        from: 'TOYS reports <reports@toys.simonlowes.cloud>',
        to: ['dev@example.com'],
        subject: 'TOYS bug: test',
        text: 'body text',
        reply_to: 'tester@example.com',
    });

    await send({ subject: 'TOYS bug: no reply', text: 'body text', replyTo: '' });
    assert.equal('reply_to' in JSON.parse(calls[1].init.body), false);

    const failingSend = resendReportMailer({
        apiKey: 're_test_key',
        from: 'TOYS reports <reports@toys.simonlowes.cloud>',
        to: 'dev@example.com',
        fetch: async () => new Response('nope', { status: 500 }),
    });
    await assert.rejects(() => failingSend({ subject: 's', text: 't', replyTo: '' }), /500/);
});

test('addressOf trusts X-Forwarded-For only from trusted proxies and cf-connecting-ip only from Cloudflare', () => {
    // Behind trusted proxy (Docker/Traefik) and Cloudflare edge.
    assert.equal(
        addressOf({
            socket: { remoteAddress: '172.18.0.2' },
            headers: {
                'x-forwarded-for': '203.0.113.9, 173.245.48.10',
                'cf-connecting-ip': '2001:0db8:abcd:0012::ff',
            },
        }),
        '2001:db8:abcd:12::/64',
    );

    // Direct non-proxy peer spoofing both headers is ignored.
    assert.equal(
        addressOf({
            socket: { remoteAddress: '198.51.100.77' },
            headers: {
                'x-forwarded-for': '203.0.113.9, 173.245.48.10',
                'cf-connecting-ip': '192.0.2.5',
            },
        }),
        '198.51.100.77',
    );
});

test('relayServer handles /health, OPTIONS and POST /v1/report, POST /, 404, 405, 413 with CORS headers', async () => {
    const allowedOrigin = 'https://toys.simonlowes.cloud';
    const seen = [];
    const handle = reportHandler({
        send: async (msg) => {
            seen.push(msg);
        },
        allow: reportLimiter({ perAddress: 10 }),
    });
    const server = relayServer(handle, { allowedOrigin });
    server.listen(0, '127.0.0.1');
    await once(server, 'listening');
    const { port } = server.address();
    const base = `http://127.0.0.1:${port}`;

    try {
        const health = await fetch(`${base}/health`);
        assert.equal(health.status, 200);
        assert.deepEqual(await health.json(), { ok: true });

        const preflight = await fetch(`${base}/v1/report`, { method: 'OPTIONS' });
        assert.equal(preflight.status, 204);
        assert.equal(preflight.headers.get('access-control-allow-origin'), allowedOrigin);
        assert.equal(preflight.headers.get('access-control-allow-methods'), 'POST, OPTIONS');
        assert.equal(preflight.headers.get('access-control-allow-headers'), 'Content-Type');

        const ok = await fetch(`${base}/v1/report`, {
            method: 'POST',
            headers: { 'content-type': 'application/json' },
            body: JSON.stringify(makeBugBody({ source: 'web' })),
        });
        assert.equal(ok.status, 200);
        assert.equal(ok.headers.get('access-control-allow-origin'), allowedOrigin);
        assert.deepEqual(await ok.json(), { ok: true });

        const rootOk = await fetch(`${base}/`, {
            method: 'POST',
            headers: { 'content-type': 'application/json' },
            body: JSON.stringify(makeBugBody({ source: 'native' })),
        });
        assert.equal(rootOk.status, 200);
        assert.equal(rootOk.headers.get('access-control-allow-origin'), allowedOrigin);

        const methodNotAllowed = await fetch(`${base}/v1/report`, { method: 'GET' });
        assert.equal(methodNotAllowed.status, 405);
        assert.equal(methodNotAllowed.headers.get('access-control-allow-origin'), allowedOrigin);

        const tooLarge = await fetch(`${base}/v1/report`, {
            method: 'POST',
            body: JSON.stringify(makeBugBody({ description: 'a'.repeat(LIMITS.body + 1) })),
        });
        assert.equal(tooLarge.status, 413);
        assert.equal(tooLarge.headers.get('access-control-allow-origin'), allowedOrigin);

        const notFound = await fetch(`${base}/unknown`);
        assert.equal(notFound.status, 404);

        assert.equal(seen.length, 2);
    } finally {
        server.close();
        await once(server, 'close');
    }
});
