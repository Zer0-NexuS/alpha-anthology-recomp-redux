"""Content-based object and link provenance. File timestamps never grant reuse."""
import hashlib
import json
from pathlib import Path
import shlex
import shutil
import subprocess
import build_toolchain_guard183 as toolchain

SCHEMA = 1
_COMPILER_INPUTS = {}
_GUARD_SOURCES = {
    str(Path(__file__).resolve()): hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
    str(Path(toolchain.__file__).resolve()): toolchain.SOURCE_SHA256,
}


def sha(path):
    with Path(path).open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def compiler_identity(command):
    resolved = Path(shutil.which(str(command)) or str(command)).resolve(strict=True)
    version=subprocess.check_output([str(command), '--version']).decode()
    extra=toolchain.compiler_files(command,resolved,version)
    records=file_records([resolved,*extra])
    key=str(resolved)
    if key in _COMPILER_INPUTS and _COMPILER_INPUTS[key]!=records:
        raise ValueError('Compiler inputs changed during this build: '+key)
    _COMPILER_INPUTS[key]=records
    identity=dict(path=str(resolved),sha256=sha(resolved),version=version)
    if extra:identity['toolchain_inputs']=file_records(extra)
    return json.dumps(identity,sort_keys=True).encode()


def dependencies(source, depfile=None):
    paths = {Path(source).resolve()}
    if depfile is not None:
        depfile = Path(depfile)
        if not depfile.is_file():
            raise ValueError('Missing compiler dependency file: ' + str(depfile))
        text = depfile.read_text().replace('\\\n', ' ')
        body = text.split(': ', 1)[-1]
        paths.update(Path(p).resolve() for p in shlex.split(body))
    return sorted(paths)


def file_records(paths):
    return [dict(path=str(p), bytes=p.stat().st_size, sha256=sha(p)) for p in sorted(set(map(Path, paths)))]


def verify_files(records):
    return all(Path(r['path']).is_file() and Path(r['path']).stat().st_size == r['bytes']
               and sha(r['path']) == r['sha256'] for r in records)


def object_record_path(obj):
    return Path(obj).with_suffix('.build.json')


def reusable_object(obj, input_key):
    """Legacy source-only tags are insufficient; verify object and all inputs."""
    try:
        record = json.loads(object_record_path(obj).read_text())
        return (record['schema'] == SCHEMA and record['input_key'] == input_key
                and sha(obj) == record['object_sha256'] and verify_files(record['inputs']))
    except (OSError, ValueError, KeyError, TypeError):
        return False


def record_object(obj, input_key, source, depfile=None, before=(), extra_inputs=()):
    if before and not verify_files(before):
        object_record_path(obj).unlink(missing_ok=True)
        Path(obj).unlink(missing_ok=True)
        raise ValueError('Build input changed during compilation: ' + str(source))
    if not _COMPILER_INPUTS:
        raise ValueError('Register compiler_identity before compiling an object')
    paths = dependencies(source, depfile)
    paths.extend(Path(p).resolve() for p in extra_inputs)
    if depfile is not None:
        paths.append(Path(depfile).resolve())
    known={str(Path(r['path']).resolve())for r in before}|{str(Path(p).resolve())for p in extra_inputs}
    selected=[records for primary,records in _COMPILER_INPUTS.items()if primary in known]
    if not selected:selected=list(_COMPILER_INPUTS.values())
    compiler_records={r['path']:r for records in selected for r in records}
    paths.extend(Path(p)for p in compiler_records)
    current=file_records(paths)
    actual={r['path']:r for r in current}
    if any(actual.get(p)!=r for p,r in compiler_records.items()):
        object_record_path(obj).unlink(missing_ok=True);Path(obj).unlink(missing_ok=True)
        raise ValueError('Compiler backend/configuration changed during compilation')
    record = dict(schema=SCHEMA, input_key=input_key, object_sha256=sha(obj),
                  inputs=current, timestamps_authorize_reuse=False)
    object_record_path(obj).write_text(json.dumps(record, sort_keys=True) + '\n')


def record_link(output, compiler, command, objects, libraries=()):
    """Bind the final bytes to checked objects, transitive inputs and libraries."""
    inputs = []
    for obj in objects:
        record = json.loads(object_record_path(obj).read_text())
        if not reusable_object(obj, record['input_key']):
            raise ValueError('Unverified link object: ' + str(obj))
        object_inputs={r['path']:r for r in record['inputs']}
        if not any(all(object_inputs.get(r['path'])==r for r in records)for records in _COMPILER_INPUTS.values()):
            raise ValueError('Object lacks actual compiler backend/configuration inputs: '+str(obj))
        inputs.extend([Path(obj), object_record_path(obj), *[Path(r['path']) for r in record['inputs']]])
    inputs.extend(map(Path, libraries))
    identity=json.loads(compiler_identity(compiler))
    resolved=Path(identity['path']);inputs.append(resolved)
    for records in _COMPILER_INPUTS.values():inputs.extend(Path(r['path'])for r in records)
    inputs.extend(map(Path,_GUARD_SOURCES))
    target = Path(output).with_suffix('.build.json')
    if target.resolve() in {Path(p).resolve() for p in inputs}:
        raise ValueError('Link receipt would depend on itself; use distinct object and artifact stems')
    for path,digest in _GUARD_SOURCES.items():
        if sha(path)!=digest:raise ValueError('Build provenance code changed during this build')
    driver_files=toolchain.link_driver_files(compiler,command,output,identity['version'])
    if driver_files is not None:
        inputs.extend(driver_files)
        before=file_records(inputs)
        target.unlink(missing_ok=True)
        # Older callers already performed a link. Repeat it once under this
        # complete before/after input check; callers may delegate their sole
        # link here to avoid that redundant first pass.
        subprocess.run(list(map(str,command)),check=True)
        if not verify_files(before)or driver_files!=toolchain.link_driver_files(compiler,command,output,identity['version']):
            raise ValueError('Link inputs changed while producing the final artifact')
        for records in _COMPILER_INPUTS.values():
            if not verify_files(records):raise ValueError('Compiler inputs changed during this build')
    record = dict(schema=SCHEMA, artifact=str(Path(output).resolve()), artifact_sha256=sha(output),
                  compiler_identity=identity, command=list(map(str, command)),
                  objects=len(objects), inputs=file_records(inputs), timestamps_authorize_reuse=False)
    if driver_files is not None:
        record.update(link_inputs_verified=True,link_driver_inputs=file_records(driver_files))
    target.write_text(json.dumps(record, indent=2, sort_keys=True) + '\n')
    return target


def verify_link(output):
    output = Path(output)
    record = json.loads(output.with_suffix('.build.json').read_text())
    if record['schema'] != SCHEMA or record['artifact_sha256'] != sha(output) or not verify_files(record['inputs']):
        raise ValueError('Final artifact or build input differs: ' + str(output))
    identity=record['compiler_identity'];command=record['command'];compiler=command[0]
    extra=toolchain.compiler_files(compiler,Path(identity['path']),identity['version'])
    if extra and identity.get('toolchain_inputs')!=file_records(extra):
        raise ValueError('Legacy or changed compiler backend/configuration receipt; rebuild required')
    if toolchain.is_driver(compiler,identity['version']):
        if not record.get('link_inputs_verified'):
            raise ValueError('Legacy link receipt lacks actual linker/default-library provenance; rebuild required')
        if record['link_driver_inputs']!=file_records(toolchain.link_driver_files(compiler,command,output,identity['version'])):
            raise ValueError('Current linker/default-library selection differs; rebuild required')
    return record
