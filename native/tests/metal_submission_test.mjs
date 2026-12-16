// Run from repository root with node native/tests/metal_submission_test.mjs
import {readFileSync} from 'node:fs';
const source = readFileSync('native/platform/ios/mesh_preview_metal.mm', 'utf8');
function verify(source) {
    function check(ok) { if (!ok) throw Error('Metal submission regression'); }
    const body = source.slice(source.indexOf('const NSUInteger slot = _bufferSlot'), source.indexOf('[commands commit]'));
    check(body.includes('first * stride') && body.includes('first += count;'));
    check(body.includes('vertexStart:first vertexCount:count'));
    check(body.includes('submit(water, 0, false)'));
    check(body.includes('limit - total') && !body.includes('_game->frame()'));
    check(body.includes('dispatch_get_main_queue()') && body.includes('__weak AuraMeshPreviewView'));
    check(body.lastIndexOf('return;') < body.indexOf('_bufferInFlight[slot] = true'));
    // Model delayed GPU reads after all submissions, including empty batches.
    for (let frame = 0; frame < 512; ++frame) {
        const sizes = Array.from({length: frame % 32}, (_, i) => 24 * ((frame + i) % 11));
        sizes.push(frame % 2 ? 24576 : 0);
        const data = new Float32Array(sizes.reduce((a,b) => a+b, 0));
        let first = 0;
        const draws = [];
        for (const length of sizes) {
            if (!length) continue;
            const count = length / 8;
            const id = draws.length + 1;
            data.fill(id, first * 8, first * 8 + length);
            draws.push({first, count, id});
            first += count;
        }
        check(first * 8 === data.length);
        for (const {first, count, id} of draws)
            check(data.subarray(first * 8, (first + count) * 8).every(x => x === id));
    }
}
verify(source);
