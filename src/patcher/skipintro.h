/* "Intro-Filme überspringen" (Playbook, Abschnitte 11 und 25), genutzt von Launcher und Tests. */
#ifndef SKIPINTRO_H
#define SKIPINTRO_H

/* Vorgabe an: gilt, solange nichts gespeichert ist. Der Schalter -skipintro geht vor der Einstellung. */
static int skip_intro_wanted(int stored, unsigned long value, int cmdline_switch)
{
    return cmdline_switch || !stored || value != 0;
}

#endif
