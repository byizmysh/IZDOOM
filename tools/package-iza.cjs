'use strict';

const assert = require('node:assert/strict');
const fs = require('node:fs/promises');
const path = require('node:path');

async function main(platform, source, output, version) {
    const root = path.resolve(__dirname, '..');
    const archive = require(path.resolve(platform, 'core/archive.cjs'));
    const tools = path.resolve(platform, 'engines/iz2s-core/tools');
    const {metadata, switch2Program} = require(path.join(tools, 'nro-package.cjs'));
    const {prepare} = require(path.join(tools, 'prepare-sd-app.cjs'));
    const program = await fs.readFile(source);
    assert(switch2Program(program), 'Expected a Switch 2 NRO built with libounce');
    const title = await metadata(program.length, (offset, size) => program.subarray(offset, offset + size));
    assert.deepEqual(title, {name: 'IZDOOM', version});

    const id = 'izdoom';
    const entry = 'switch/app.json';
    const file = 'launcher.nro';
    const descriptor = {
        format: 'izlauncher.module',
        formatVersion: 1,
        apiVersion: 1,
        id,
        name: title.name,
        author: 'IZMYSH',
        version,
        moduleVersion: version,
        platforms: ['linux-x64', 'linux-arm64'],
        requires: {platformApi: 1, shell: 'izlauncher', consoleAbi: 1},
        switch: {entry, downloadName: 'izdoom.iza', abi: 1, files: [entry, 'switch/' + file]},
        dependencies: [],
        settingsSchema: [],
        license: 'GPL-2.0-only',
    };
    const manifest = {id, format: 'izlauncher.nro-app', abi: 1, target: 'switch2', program: file};
    const json = data => Buffer.from(JSON.stringify(data, null, 2) + '\n');
    const files = [
        {name: 'module.json', bytes: json(descriptor)},
        {name: entry, bytes: json(manifest)},
        {name: 'switch/' + file, bytes: program},
    ];
    for (const name of ['README.md', 'INSTALL-IZ2S.md', 'BUILD-FROM-SOURCE.md',
        'RELEASE_NOTES.md', 'RELEASE_NOTES.ru.md', 'docs/VALIDATION.md', 'assets/izdoom-icon.png',
        'LICENSE', 'LICENSE-SCOPE.md', 'NOTICE.md', 'LICENSES/DOOM1-SHAREWARE.txt']) {
        files.push({name, bytes: await fs.readFile(path.join(root, name))});
    }
    files.push({name: 'checksums.json', bytes: json({
        algorithm: 'sha256',
        files: Object.fromEntries(files.map(({name, bytes}) => [name, archive.sha(bytes)])),
    })});

    const stage = await fs.mkdtemp(path.join(path.dirname(path.resolve(output)), '.iza-'));
    try {
        const bundle = path.join(stage, 'izdoom.iza');
        await fs.writeFile(bundle, archive.encode(files));
        const imported = await prepare(bundle, stage);
        assert.equal(imported.id, id);
        assert.equal(imported.format, '.nro');
        assert.equal(imported.version, version);
        assert(program.equals(await fs.readFile(path.join(imported.folder, file))),
            'IZ2S import produced a different NRO');
        await fs.rename(bundle, output);
    } finally {
        await fs.rm(stage, {recursive: true, force: true});
    }
}

main(...process.argv.slice(2)).catch(error => {
    console.error(error.message);
    process.exitCode = 1;
});
