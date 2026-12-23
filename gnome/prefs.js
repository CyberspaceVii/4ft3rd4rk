import Adw from 'gi://Adw';
import Gio from 'gi://Gio';
import Gtk from 'gi://Gtk';

import {ExtensionPreferences} from 'resource:///org/gnome/Shell/Extensions/js/extensions/prefs.js';

export default class FourAfterDarkPrefs extends ExtensionPreferences {
    fillPreferencesWindow(window) {
        const settings = this.getSettings();
        window._settings = settings;
        const page = new Adw.PreferencesPage();
        window.add(page);

        const group = new Adw.PreferencesGroup({
            title: '4ft3rd4rk',
            description: 'Plays when the session goes idle; any key, click or mouse ' +
                'movement brings your desktop back. It does not lock. GNOME still ' +
                'blanks the screen at its own time (Settings → Power → Screen Blank), ' +
                'so set that longer than the delay below.',
        });
        page.add(group);

        const spin = (key, title, subtitle, lower, upper, step, digits) => {
            const row = new Adw.SpinRow({
                title, subtitle, digits,
                adjustment: new Gtk.Adjustment({lower, upper, step_increment: step,
                    page_increment: step * 10}),
            });
            settings.bind(key, row, 'value', Gio.SettingsBindFlags.DEFAULT);
            group.add(row);
        };
        spin('delay', 'Start after', 'Minutes of inactivity', 1, 120, 1, 0);
        spin('count', 'Toasters', 'How many fly at once', 1, 50, 1, 0);
        spin('speed', 'Speed', 'Animation speed multiplier', 0.1, 3, 0.1, 1);

        const preview = new Adw.ActionRow({
            title: 'Preview',
            subtitle: 'Starts one second after clicking; move the mouse to stop',
        });
        const button = new Gtk.Button({label: 'Preview', valign: Gtk.Align.CENTER});
        button.connect('clicked', () => settings.set_int('preview', settings.get_int('preview') + 1));
        preview.add_suffix(button);
        preview.activatable_widget = button;
        group.add(preview);
    }
}
