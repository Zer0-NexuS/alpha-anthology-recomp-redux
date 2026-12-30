"""Require target Windows captures for every widescreen edition before release."""

import json
from pathlib import Path
import re
import struct
import subprocess

from verify_release_inventory import sha

ROOT = Path(__file__).resolve().parents[1]
BRANDED_PLAYERS = ('AlphaAnthology.exe', 'AlphaMax.exe', 'AlphaPublicity.exe', 'AlphaSaturn.exe',
                   'AlphaDreamcast.exe', 'AlphaNaomi.exe')
TARGET_RENDERERS = {'AlphaAnthology.exe': 'direct3d11', 'AlphaMax.exe': 'direct3d11',
                    'AlphaSaturn.exe': 'direct3d11', 'AlphaPublicity.exe': 'vulkan'}
EXTRA_EDITIONS = {'gemfighter': ('AlphaAnthology.exe', [str(n) for n in range(8)]),
                  'sfz3mix': ('AlphaAnthology.exe', [str(n) for n in
                      (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18,
                       20, 21, 22, 24, 25, 26, 27, 28, 29)])}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def target_gpu(record, player):
    # Publicity's maintained GPU tile renderer is Vulkan. The other players
    # use D3D11. Verify the real component backend rather than relabeling it.
    return (record.get('platform') == 'Windows' and record.get('hardware_gpu') is True
            and str(record.get('renderer', '')).casefold() == TARGET_RENDERERS[player])


def required_layouts(edition):
    screens = {'title', 'character-select', 'versus', 'post-match', 'pause'}
    if edition in {'alpha3', 'upper-ps2', 'max-psp', 'saturn-japanese', 'saturn-english'}:
        screens.add('arcade-map')
    if edition.startswith('saturn-'):
        screens.add('profile')
    if edition in {'alpha2', 'alpha2gold', 'zero2alpha'}:
        screens.add('grass-transition')
    return screens


def capture_context(record, edition, scenario, aspect, position, player_sha256, source_tree):
    require(isinstance(record, dict), 'Missing captured evidence record')
    expected = dict(edition=edition, scenario=scenario, aspect=aspect,
                    position=position, player_sha256=player_sha256, source_tree=source_tree)
    require(record.get('context') == expected,
            'Captured evidence identifies another player, source, stage, screen or aspect')
    require(type(record.get('frame')) is int and record['frame'] >= 0,
            'Captured evidence has no actual runtime frame')
    return tuple(expected.values())


def verify_labels(install):
    text = (ROOT/'src/build_version.h').read_text()
    labels = re.findall(r'^#define ALPHA_BETA_LABEL "([^"]+)"$', text, re.M)
    require(len(labels) == 1, 'The collection must have one unconditional release label')
    expected = 'Street Fighter Alpha Anthology ' + labels[0]
    for name in BRANDED_PLAYERS:
        payload = (install/name).read_bytes()
        require(expected.encode() in payload or expected.encode('utf-16le') in payload,
                'Incorrect collection release label in ' + name)
        for encoding in ('ascii', 'utf-16le'):
            require('Street Fighter Alpha Anthology (RC'.encode(encoding) not in payload,
                    'Conflicting collection release labels in ' + name)
    return labels[0]


def verify_visuals(install, proof, proof_path, source_tree):
    from package_full_anthology import EDITION_PLAYERS

    require(proof.get('windows_gpu_execution') is True,
            'Release blocked: the exact Windows players have no completed GPU playthrough')
    require(proof.get('open_regressions') == [], 'Release blocked: reported regressions remain open')
    require(proof.get('source_tree') == source_tree, 'Visual verification identifies another source tree')
    audit = proof.get('windows_visual_audit')
    require(isinstance(audit, dict), 'Missing all-edition Windows visual audit')
    expected = json.loads((ROOT/'reference/retail_stage_inventories.json').read_text())
    players = dict(EDITION_PLAYERS)
    for edition, (player, stages) in EXTRA_EDITIONS.items():
        expected[edition] = stages
        players[edition] = player
    require(set(audit) == set(players), 'Windows visual audit omits an edition or region')
    digests = {name: sha(install/name) for name in set(players.values())}
    evidence_root = proof_path.parent.resolve()
    claimed_paths = {}

    def evidence(record, image=False, context=None):
        require(isinstance(record, dict), 'Missing captured evidence record')
        identity = capture_context(record, *context, source_tree)
        relative = Path(record.get('path', ''))
        require(not relative.is_absolute() and relative.parts and '..' not in relative.parts,
                'Invalid visual evidence path')
        path = evidence_root/relative
        resolved = path.resolve()
        require(resolved not in claimed_paths or claimed_paths[resolved] == identity,
                'A capture was reused for another audit scenario: ' + str(relative))
        claimed_paths[resolved] = identity
        require(path.resolve().is_relative_to(evidence_root) and not path.is_symlink(),
                'Visual evidence escapes its directory')
        require(path.is_file() and sha(path) == record.get('sha256'),
                'Visual evidence is missing or has changed: ' + str(relative))
        require(record.get('visual_review_passed') is True, 'Visual review is still open: ' + str(relative))
        if image:
            from PIL import Image
            with path.open('rb') as stream:
                header = stream.read(24)
            require(len(header) == 24 and header[:8] == b'\x89PNG\r\n\x1a\n'
                    and header[12:16] == b'IHDR' and struct.unpack('>II', header[16:24]) == (1920, 1080),
                    'Expected an actual 1920x1080 PNG capture: ' + str(relative))
            with Image.open(path) as picture:
                picture.verify()
        else:
            with path.open('rb') as stream:
                header = stream.read(32)
            require(len(header) == 32 and header[4:8] == b'ftyp' and path.stat().st_size > 4096,
                    'Expected a captured MP4 motion clip: ' + str(relative))
            require(record.get('frames', 0) >= 120 and record.get('flicker_review_passed') is True,
                    'Motion or flicker review is incomplete: ' + str(relative))
            streams = json.loads(subprocess.check_output([
                'ffprobe', '-v', 'error', '-select_streams', 'v:0', '-count_packets',
                '-show_entries', 'stream=width,height,nb_read_packets', '-of', 'json', str(path)
            ], text=True, timeout=60)).get('streams', [])
            require(len(streams) == 1 and streams[0].get('width') == 1920
                    and streams[0].get('height') == 1080
                    and int(streams[0].get('nb_read_packets', 0)) >= 120,
                    'Captured motion clip has insufficient video coverage: ' + str(relative))

    positions = 0
    for edition, player in players.items():
        result = audit[edition]
        require(result.get('player_sha256') == digests[player], 'Stale Windows visual audit for ' + edition)
        require(target_gpu(result, player),
                'Target Windows GPU evidence is missing for ' + edition)
        label = re.search(r'^#define ALPHA_BETA_LABEL "([^"]+)"$',
                          (ROOT/'src/build_version.h').read_text(), re.M).group(1)
        require(result.get('window_title') == 'Street Fighter Alpha Anthology ' + label, 'Stale Windows title bar in ' + edition)
        layouts = result.get('layouts', {})
        require(set(layouts) == required_layouts(edition), 'Alignment screen coverage is incomplete for ' + edition)
        for screen, modes in layouts.items():
            require(set(modes) == {'4:3', '16:9'}, 'Missing alignment screen aspect in ' + edition+'/'+screen)
            for mode, capture in modes.items():
                evidence(capture, image=True,
                         context=(edition, 'layout/'+screen, mode, 'screen', digests[player]))
        stages = result.get('stages', {})
        require(set(stages) == set(expected[edition]), 'Stage coverage is incomplete for ' + edition)
        for stage, modes in stages.items():
            require(set(modes) == {'4:3', '16:9'}, 'Both aspect ratios are required for ' + edition+'/'+stage)
            for mode, captures in modes.items():
                require(set(captures) == {'left', 'center', 'right', 'motion'},
                        'Missing stage endpoints or motion in ' + edition+'/'+stage+'/'+mode)
                for position in ('left', 'center', 'right'):
                    evidence(captures[position], image=True,
                             context=(edition, 'stage/'+stage, mode, position, digests[player]))
                    positions += 1
                evidence(captures['motion'],
                         context=(edition, 'stage/'+stage, mode, 'motion', digests[player]))
    for check, player in {'alpha3_super_finish': 'AlphaAnthology.exe',
                          'mix_title_attract': 'AlphaAnthology.exe',
                          'publicity_super_finish': 'AlphaPublicity.exe',
                          'saturn_meter_restore': 'AlphaSaturn.exe'}.items():
        result = proof.get('checks', {}).get(check, {})
        require(target_gpu(result, player) and result.get('player_sha256') == digests[player]
                and result.get('passed') is True,
                'A critical regression needs target Windows verification: ' + check)
        captures = result.get('windows_captures', {})
        require(set(captures) == {'4:3', '16:9'}, 'Missing Windows aspect coverage for ' + check)
        for mode, record in captures.items():
            require(set(record) == {'image', 'motion'}, 'Missing Windows evidence for ' + check)
            evidence(record['image'], image=True,
                     context=(player, 'critical/'+check, mode, 'screen', digests[player]))
            evidence(record['motion'],
                     context=(player, 'critical/'+check, mode, 'motion', digests[player]))
    return {'windows_stage_positions_reviewed': positions, 'source_tree': source_tree,
            'players': digests, 'all_widescreen_editions': sorted(players)}
