#!/usr/bin/env python3
"""state_check.py <file.jsonl or folder>...: the launcher's state against its screens (BT-195).

Reads what MW3_LAUNCHER_STATE writes: a line of JSON for each change, with the state (the kit's
docs/plan-launcher-pages.md, 2.2), the question, the notes and, under "shown", every word and button the screen had at
that moment. Each screen is drawn again here from the state alone, as a page would, and compared with "shown", both
ways: a word on the screen the state can't give is an error, and so is one the state gives that the screen lacks. The
labels and headings below are the page's own; the rest has to come from the state.

Exit 0: all the same. 1: a difference (printed). 2: nothing to compare.
"""
import json
import os
import sys

ARROW, DOT = ' \u2192 ', ' \u00b7 '
OWN_FINDER = ('mw3', 'pm')  # their find screens are the launcher's own (BT-130); every other game's is its setup's


def flat(s):
    return ' '.join(s.split())


def fits(shown, want):
    """The same words, or the screen's cut with "..." where they didn't fit."""
    shown, want = flat(shown).replace('\u2026', '...'), flat(want).replace('\u2026', '...')
    if shown == want:
        return True
    if '...' not in shown:
        return False
    head, tail = shown.split('...', 1)
    return want.startswith(head) and (not tail or want.endswith(tail.split('...')[-1]))


def mb(n):
    return '%.1f MB' % (n / 1e6) if n < 1e7 else '%.0f MB' % (n / 1e6)


def button(label, on=True, sub='', right=None, tag=None):
    b = {'label': label, 'on': bool(on), 'sub': sub}
    if right is not None:
        b['right'] = right
    if tag is not None:
        b['tag'] = tag
    return b


class Page:
    def __init__(self, line):
        self.s, self.q, self.notes, self.v = line['state'], line['question'], line['notes'], line['shown']
        self.games = self.s['games']
        self.listed = [g for g in self.games if g['listed']]
        self.busy = any(j['status'] == 'working' and not j['background'] for j in self.s['jobs'])
        self.covered = bool(self.v['quit'])

    def game(self, key):
        for g in self.games:
            if g['key'] == key:
                return g
        raise KeyError('the state has no game %r' % key)

    def status(self, *more):
        """The status line: the last message, or one of `more`; the page may have let it go."""
        said = [self.s['messages'][-1]['words']] if self.s['messages'] else []
        for w in list(more) + said:
            if self.v['status'] and fits(self.v['status'], w):
                return self.v['status']
        return '' if not self.v['status'] else (said[-1] if said else '')

    def draw(self):
        w = {k: '' for k in ('game', 'title', 'words', 'text', 'path', 'status', 'stage', 'message', 'percent', 'package', 'empty')}
        w.update(lines=[], notes=[], items=[], banner=None, rows=[], files=[], page_notes=[], buttons={})
        w['heading'], w['quit'], w['quit_text'] = self.s['launcher']['title'], '', ''
        g = self.game(self.v['about']) if self.v['about'] else None  # None: the launcher's own screen
        if g:
            w['game'] = g['heading']
        w['picker'] = self.v['picker'] if self.s['picking'] else ''  # which picker is the page's to know
        w['status'] = self.status()
        getattr(self, 'draw_' + self.v['screen'])(w, g)
        if self.covered:  # the question over any screen, which waits
            for b in (b for group in w['buttons'].values() for b in group):
                b['on'] = False
            if self.q and self.q['id'] == 'quit':
                w['quit'], w['quit_text'] = self.q['title'], ' '.join(self.q['lines'])
                w['buttons']['quit'] = [button(c['words']) for c in self.q['choices']]
        return w

    # ---- the main screen ----
    def draw_main(self, w, _):
        L = self.s['launcher']
        w['package'] = L['name'] + ' ' + L['version']
        if L['online'] is False and not self.listed:
            w['empty'] = ("Can't connect to the internet, and no game is installed yet.\n\n"
                          'Check your connection or firewall, then press CHECK FOR UPDATES to try again.')
        b = w['buttons']
        if self.listed:
            g = self.game(self.v['picked'])
            soon = self.soon(g)
            coming = next((j for j in self.s['jobs'] if g['next']['action'] == 'cancel' and j['id'] == g['next']['input']['job']), None)
            w['banner'] = {'title': g['title'], 'eyebrow': g['series'], 'desc': g['description'], 'on': not soon, 'lines': [],
                           'tag': {'new': 'NEW RELEASE', 'featured': 'FEATURED', None: ''}[g['featured']]}
            if coming:
                w['banner']['lines'] = [(coming['words'] or 'Getting its game files') +
                                        (DOT + '%d%%' % int(coming['fraction'] * 100 + 0.5) if coming['fraction'] else '')]
            b['banner'] = [self.main_button(g, soon, coming)]
            if g['update'] and not coming:
                b['banner'].append(button('UPDATE TO ' + g['update']['version'], g['can']['update'] is True))
            if not soon and (g['installed'] or g['status'] != 'checking'):
                b['banner'].append(button('', not self.busy))
            b['covers'] = [button(x['title'], True, x['series'], tag='FEATURED' if x['featured'] else '') for x in self.listed]
        updates = [x for x in self.listed if x['update']]
        n = len(updates) + bool(L['update'])
        box = self.v['variant']
        label = 'CHECKING...' if L['checking'] and self.shown_label('row', 1) == 'CHECKING...' else 'UPDATE ALL (%d)' % n if n else 'CHECK FOR UPDATES'
        b['row'] = [button(''), button(label, not self.busy and not box and label != 'CHECKING...'), button('QUIT')]
        if box or self.v['drop']:
            for x in (x for group in b.values() for x in group):
                x['on'] = False
        if box == 'updates':
            w['title'], w['text'] = 'UPDATE ALL?', 'Untick any you want to leave for now.'
            b['ticks'] = [button(x['name'], not x['running'], x['installed']['version'] + ARROW + x['update']['version'],
                                 'running: close it to update' if x['running'] else '') for x in updates]
            if L['update']:
                b['ticks'].append(button(L['name'], True, L['version'].split('-')[0] + ARROW + L['update']['version'], 'last: it restarts'))
            b['box'] = [button('UPDATE ALL', any('ticked' in t['kind'].split() and t['on'] for t in self.v['buttons'].get('ticks', []))), button('CANCEL')]
        elif box:
            self.update_box(w, b, box == 'updated')
        if self.v['drop']:
            b['row'][0]['on'] = True  # the gear puts it away
            b['settings'] = [dict(button(x['name'], True, x['brief']), kind='switch set' if x['value'] else 'switch') for x in self.s['settings']]

    def shown_label(self, group, at):
        v = self.v['buttons'].get(group, [])
        return v[at]['label'] if at < len(v) else ''

    def soon(self, g):
        return g['status'] == 'coming' or bool(g['status'] == 'unavailable' and g['problem'] and g['problem']['code'] == 'no_build')

    def main_button(self, g, soon, coming):
        if coming:
            return button('CANCEL')
        if g['running']:
            return button('RUNNING', False)
        if soon:
            return button('COMING SOON', False)
        label = 'DOWNLOAD' if not g['installed'] else 'SET UP' if g['next']['missing'] else 'PLAY'
        return button(label, g['next']['can'] is True)

    def update_box(self, w, b, ended):
        rows = [j for j in self.s['jobs'] if j['kind'] in ('update', 'launcher_update') and not j['background'] and j['group']]
        own = [i for i in self.v['items'] if i['state'] in ('left for now', "skipped: it's running")]  # unticked: the page's own
        w['title'] = 'UPDATES' if ended else 'UPDATING'
        at = 0
        for i in self.v['items']:
            if i in own:
                w['items'].append(i)
            elif at < len(rows):
                j = rows[at]
                at += 1
                w['items'].append({'name': j['title'], 'version': (j['from'] + ARROW if j['from'] else '') + j['to'], 'state': j['words'], 'kind': i['kind']})
        for j in rows[at:]:
            w['items'].append({'name': j['title'], 'version': '', 'state': j['words'], 'kind': ''})
        waits = ended and any(j['kind'] == 'launcher_update' and j['status'] == 'waiting' for j in rows)
        if waits:
            w['text'] = "One didn't update, so the launcher waits for you: it restarts."
        b['box'] = [button('CANCEL')] if not ended else [button('UPDATE LAUNCHER')] * waits + [button('CLOSE')]

    # ---- a game's page ----
    def draw_game(self, w, g):
        b = w['buttons']
        if self.v['variant'] == 'ask':
            q = self.question('uninstall')
            w['title'], w['lines'] = q['title'], q['lines']
            b['plates'] = [button(c['words'], True, c['more']) for c in q['choices'] if c['id'] != 'no']
            b['foot'] = [button(c['words']) for c in q['choices'] if c['id'] == 'no']
            return
        b['tabs'] = [button('SETTINGS'), button("WHAT'S NEW")]
        b['foot'] = [button('BACK')]
        if self.v['variant'] == 'notes':
            w['page_notes'] = self.notes_lines()
            return
        still = not self.busy and not g['running']
        needs = [f for f in g['files'] if not f['own']]
        lacking = [f for f in needs if f['status'] in ('missing', 'unknown')]
        words, at, at_button = self.rebuild(g, lacking)
        w['rows'] = [{'title': g['title'], 'lines': [words, at]}]
        b['r0'] = [button('LOCATE', g['can']['locate'] is True)] if g['can']['locate'] is not False else []
        b['r0'] += [at_button] if at_button else []
        if not b['r0']:
            del b['r0']
        for k, f in enumerate(g['files']):
            of = g if f['own'] else self.game(f['game'])
            w['files'].append({'title': f['name'], 'desc': f['words'], 'tag': 'missing' if f['status'] in ('missing', 'unknown') else 'linked'})
            opens_page = not f['own'] and not of['installed']
            b['f%d' % k] = [button('LOCATE', still and (opens_page or of['can']['files_open'] is not False))]
            if f['download']:
                b['f%d' % k].append(button('DOWNLOAD', still and of['can']['files_download'] is not False))
        more = []
        if g['can']['configure'] is not False:
            more.append(button('CONFIGURE', g['can']['configure'] is True))
        if g['can']['controls_open'] is not False:
            more.append(button('CONTROLLERS'))
        b['foot'] = more + b['foot']

    def rebuild(self, g, lacking):
        i, can = g['installed'], g['can']
        if i:
            v = 'Version ' + i['version'] if i['version'] else ''
            if i['from'] == 'package':
                return (v + ', part of this package.' if v else 'Part of this package.'), i['folder'], None
            if i['from'] == 'launcher':
                words = (v or 'Installed') + ('. Update %s is ready.' % g['update']['version'] if g['update'] else ', up to date.')
                return words + ' Another copy is linked too.' * g['linked_too'], 'Linked: ' + i['folder'], button('UNINSTALL', can['uninstall'] is True)
            why = can['uninstall'] if isinstance(can['uninstall'], str) and 'UNLINK' not in can['uninstall'] else ''
            return (v + ', linked.' if v else 'Linked.') + (' ' + why if why else ''), 'Linked: ' + i['folder'], button('UNLINK', can['unlink'] is True)
        problem = g['problem']['code'] if g['problem'] else ''
        words = ('Not installed. Checking GitHub for the newest version...' if g['status'] == 'checking' else
                 "Not installed. GitHub can't be reached right now." if problem == 'offline' else
                 'Not installed. No download for this computer yet.' if self.soon(g) else
                 'Not installed. Version %s is on GitHub.' % g['newest']['version'])
        names = [self.game(f['game'])['name'] for f in lacking]
        at = 'Locate %s below first.' % (', '.join(names[:-1]) + ' and ' + names[-1] if len(names) > 1 else names[0]) if names else ''
        return words, at, button('DOWNLOAD', can['install'] is True and not lacking)

    def notes_lines(self):
        n, out = self.notes, []
        if n['credit']:
            out += [n['credit'], '']
        head = len(out)
        if not n['notes']:
            out.append(n['words'])
        for v in n['notes']:
            if len(out) > head:
                out.append('')
            out.append('VERSION ' + v['version'] + ' (INSTALLED)' * v['installed'])
            out += [x['text'] for x in v['lines']] or ['(No notes with this release.)']
        return out

    # ---- finding the player's own copy ----
    def draw_find(self, w, g):
        f, b = self.s['finder'], w['buttons']
        own = next(x for x in g['files'] if x['own'])
        two = g['key'] in OWN_FINDER
        w['words'] = f['words']
        used, in_use = '', own['folder'] or not two and g['status'] == 'ready' and not g['problem']
        if in_use:
            if g['key'] == 'mw3':
                used = 'Using MechWarrior 3 %s at %s' % (own['version'], own['folder'])
                used += {(): '', ('movies', 'music'): '. No movies or music.', ('movies',): '. No movies.', ('music',): '. No music.'}[tuple(own['lacks'])]
            elif g['key'] == 'pm':
                used = "Using Pirate's Moon at " + own['folder']
                used += {(): '', ('music', 'full-quality sounds'): '. No music, low-quality sounds.', ('music',): '. No music.',
                         ('full-quality sounds',): '. Low-quality sounds.'}[tuple(own['lacks'])]
            else:
                used = 'In use: ' + (own['version'] + ', ' if own['version'] else '') + (own['folder'] or '')
        w['status'] = self.status(used) or (used if not self.v['status'] else '')
        find, pick = [], []
        if f['can_download']:
            find.append(button('RETRY THE DOWNLOAD' if g['problem'] else 'DOWNLOAD THE GAME FILES', True, own['download']['from'] + DOT + mb(own['download']['bytes'])))
        if in_use and not two:
            find.append(button('PICK A FILE', True, f['pick_words']))
            pick.append(button('PICK A FOLDER'))
        else:
            find.append(button('FIND THE GAME', True, f['pick_words']))
            pick += [button('PICK A FILE'), button('PICK A FOLDER')]
            data = [d for d in self.s['launcher']['data_folders'] if d['game'] == (None if g['key'] == 'mw3' else g['key'])]
            if two and data and data[0]['movable'] and len(self.v['buttons'].get('pick', [])) == 3:  # only from the game's page
                pick.append(button('MY DATA FOLDER'))
        b['find'], b['pick'], b['foot'] = find, pick, [button('BACK')]
        if f['can_add'] and two:
            b['disc'] = [button('ADD FROM MY DISC', True, 'A disc in a drive, its image, a download (.zip) or any file of it')]

    def draw_copies(self, w, g):
        w['title'] = g['name'].split(': ')[-1].upper() + ' ON THIS COMPUTER'
        w['words'] = "Pick the copy to use: it is copied into the game's folder, with its music and movies."
        b = w['buttons']
        copies = [button(c['folder'], not c['in_use'], ('IN USE' + DOT if c['in_use'] else '') + c['words'] + DOT +
                         ('missing: ' + ', '.join(c['lacks']) if c['lacks'] else 'nothing missing')) for c in self.s['finder']['found'][:4]]
        if copies:
            b['copies'] = copies
        b['pick'] = [button('PICK A FILE', True, 'An image, a .zip, or Mech3.exe'), button('PICK A FOLDER', True, "An installed copy's, or the disc's")]
        b['foot'] = [button('BACK')]

    # ---- questions ----
    def question(self, *ids):
        if not self.q or (ids and self.q['id'] not in ids):
            raise KeyError('the question is %s, not %s' % (self.q and self.q['id'], ' or '.join(ids)))
        return self.q

    def draw_confirm(self, w, _):
        last = self.s['messages'][-1] if self.s['messages'] else {'code': ''}
        if not self.q and last['code'] == 'graphics':  # what Linux lacks to draw a game: an error, PLAY its TRY AGAIN
            w['words'], w['status'], w['buttons'] = last['words'], '', {'go': [button('TRY AGAIN'), button('BACK')]}
            return
        q = self.question()
        w['title'], w['words'] = q['title'], ' '.join(q['lines'])
        if q['folder']:
            w['path'] = ('Into ' if q['id'] == 'use_files' else '') + q['folder']
        # Where each button sits is the screen's: the same ones, wherever they are.
        want = [button(c['words'], True, c['more']) for c in q['choices']] + [button('CHANGE FOLDER')] * bool(q['folder'])
        for group, shown in self.v['buttons'].items():
            w['buttons'][group] = []
            for s in shown:
                k = next((k for k, x in enumerate(want) if x['label'] == s['label']), None)
                if k is not None:
                    w['buttons'][group].append(want.pop(k))
        if want:
            w['buttons']['not on the screen'] = want

    def draw_notes(self, w, _):
        q = self.question('before_play')
        w['notes'] = q['lines']
        for c in q['choices']:
            w['buttons'].setdefault('disc' if c['id'] == 'add' else 'foot', []).append(button(c['words'], True, c['more']))

    # ---- the rest ----
    def draw_data(self, w, g):
        d = next(d for d in self.s['launcher']['data_folders'] if d['game'] == (None if g['key'] == 'mw3' else g['key']))
        w['words'], w['path'] = 'Your settings, pilots, saved games and converted movies are in:', d['folder']
        w['buttons'] = {'plates': [button('MOVE IT TO ANOTHER FOLDER', True, 'Copied, checked, then switched. The old copy goes only if you say so')] +
                        [button('MOVE IT BACK TO THE USUAL FOLDER')] * d['elsewhere'], 'foot': [button('BACK')]}

    def draw_work(self, w, _):
        w['buttons'] = {'foot': [button('CANCEL')]}
        j = next((j for j in self.s['jobs'] if j['status'] == 'working' and not j['background']), None)
        if not j:
            return
        at = next((x for x in self.s['groups'] if x['id'] == j['group']), None) or j
        w['title'], w['stage'], w['message'] = j['title'], at['words'], at['part']
        w['percent'] = self.v['percent'] if abs(int(self.v['percent'][:-1]) - at['fraction'] * 100) < 1.5 else '%d%%' % round(at['fraction'] * 100)

    def draw_controls(self, w, g):
        c = self.s['controls']
        w['title'], s = 'CONTROLLERS', c['setting_up']
        if s:
            keys = s['device'] == 'd0'
            it = 'THE KEYBOARD' if keys else next(d['name'] for d in c['devices'] if d['id'] == s['device']).upper()
            w['words'] = 'Setting up ' + it + (": its layout first, then the game's buttons." if s['layout'] else '.')
            if s['step']:
                w['words'] += ' Step %d of %d.' % (s['step'], s['steps']) + (' Hold any %s to skip this one.' % ('key' if keys else 'button')) * s['can_skip']
            w['words'] += ' ' + s['stop']
            held = self.v['path'][len(s['words']):]  # how long a button is held: bars, the screen's own
            w['path'] = s['words'] + (held if not held.strip(' |') else '')
            w['buttons'] = {'foot': [button('CANCEL')]}
            return
        w['words'] = ('Set up a controller or the keyboard for ' + g['name'] + ': press each button it asks for. Hold a button to skip one that can be '
                      "skipped. In the game, the controller's hotkey and its top button open the menu; the hotkey and Start held a second quit.")
        if len(c['devices']) == 1:
            w['path'] = 'No controller is connected.'
        w['buttons'] = {'plates': [button('SET UP ' + d['name'].upper(), not g['running'], 'Close the game first' if g['running'] else d['words'])
                                   for d in c['devices']], 'foot': [button('BACK')]}


def differ(at, shown, want, out):
    """`want` against the same of `shown`: a text as the screen fitted it, a list in order, a table by its own keys."""
    if isinstance(want, str):
        text = shown['text'] if isinstance(shown, dict) else shown
        if not fits(text, want):
            out.append('%s: the screen has %r, the state gives %r' % (at, text, want))
    elif isinstance(want, bool):
        if bool(shown) != want:
            out.append('%s: %s on the screen, %s by the state' % (at, shown, want))
    elif isinstance(want, list):
        if len(shown) != len(want):
            out.append('%s: %d on the screen, %d by the state: %s / %s' % (at, len(shown), len(want), json.dumps(shown)[:300], json.dumps(want)[:300]))
        for k, (a, b) in enumerate(zip(shown, want)):
            differ('%s %d' % (at, k + 1), a, b, out)
    elif isinstance(want, dict):
        for k, b in want.items():
            differ('%s %s' % (at, k), shown.get(k, ''), b, out)


def compare(line):
    out, v = [], line['shown']
    try:
        want = Page(line).draw()
    except (KeyError, StopIteration, TypeError, IndexError) as e:
        return ['cannot be drawn from the state: %s: %s' % (type(e).__name__, e)]
    if v['screen'] == 'main':  # the lists behind the other screens stay as they were
        v = dict(v, rows=[], files=[])
    else:
        v = dict(v, banner=[])
    if v['screen'] == 'game' and v['variant']:
        v = dict(v, rows=[], files=[])
    elif v['screen'] != 'game':
        v = dict(v, rows=[], files=[])
    banner, shown = want.pop('banner'), v['banner'][0] if v['banner'] else {'title': ''}
    if banner:
        lines = banner.pop('lines')
        differ('banner', shown, banner, out)
        differ('banner lines', shown['lines'], lines, out)
    elif shown['title']:
        out.append('banner: %r on the screen, none by the state' % shown['title'])
    groups = {k: b for k, b in v['buttons'].items() if b}
    buttons = {k: b for k, b in want.pop('buttons').items() if b}
    for k in sorted(set(groups) | set(buttons)):
        differ('buttons %s' % k, groups.get(k, []), buttons.get(k, []), out)
    asking = v['screen'] == 'notes' or v['screen'] == 'confirm' and bool(v['title'] or line['question']) or v['variant'] == 'ask' and v['screen'] == 'game' or bool(v['quit'])
    if line['state']['asking'] != asking:
        out.append('asking: %s on the screen, %s by the state' % (asking, line['state']['asking']))
    for k, b in want.items():
        differ(k, v[k], b, out)
    return out


def main(args):
    files = []
    for a in args:
        files += sorted(os.path.join(a, f) for f in os.listdir(a) if f.endswith('.jsonl')) if os.path.isdir(a) else [a]
    lines = skipped = bad = 0
    screens, seen = {}, set()
    for f in files:
        with open(f, encoding='utf-8') as h:
            for n, text in enumerate(h, 1):
                line = json.loads(text)
                name = line['shown']['screen'] + ('/' + line['shown']['variant'] if line['shown']['variant'] else '')
                if name == 'update':  # the update's notes as a shot draws them: no player reaches it since UPDATE ALL's box
                    skipped += 1
                    continue
                lines += 1
                screens[name] = screens.get(name, 0) + 1
                found = compare(line)
                bad += bool(found)
                for d in found:
                    if (name, d) not in seen:
                        seen.add((name, d))
                        print('%s:%d: %s: %s' % (os.path.basename(f), n, name, d))
    print('state_check: %d states in %d files, %d not as their screen (%d of the update screen left out): %s' %
          (lines, len(files), bad, skipped, ', '.join('%s %d' % x for x in sorted(screens.items()))))
    return 2 if not lines else 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
