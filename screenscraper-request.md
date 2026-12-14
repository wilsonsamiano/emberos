# ScreenScraper developer access request: Ember OS

Post this in the ScreenScraper forum, in the section for developer access
requests (in French: "Demande d'identifiants développeur" / API). The French
version is first, since the forum is French; the English version follows, and
you can post both. It is ready to post as is.

---

## Français

**Objet : Demande d'identifiants développeur — Ember OS**

Bonjour,

Je développe **Ember OS**, un système libre (Linux/Buildroot) pour la console
portable Anbernic RG34XX (Allwinner H700). C'est une interface simple pour
lancer ses jeux rétro avec RetroArch, pensée pour la petite taille d'écran
(720x480) et pour une utilisation au téléviseur.

Code source : https://github.com/wilsonsamiano/emberos

Je souhaiterais des identifiants développeur (devid / devpassword) pour que
Ember OS puisse récupérer, à la demande de l'utilisateur :

- les vidéos des jeux (de préférence « video-normalized », pour un petit
  appareil),
- les jaquettes (box-2D) quand elles manquent ailleurs,
- éventuellement les noms, années, genres et nombre de joueurs.

Fonctionnement prévu :

- Chaque utilisateur saisit **son propre compte ScreenScraper** (ssid /
  sspassword) ; aucun compte partagé n'est intégré.
- Recherche par CRC/MD5 du fichier et par nom, un seul thread par défaut
  (ou le nombre de threads autorisé pour le compte de l'utilisateur), en
  respectant les quotas renvoyés par l'API.
- Tout est mis en cache sur la carte SD : chaque jeu n'est demandé qu'une
  fois, et uniquement lorsque l'utilisateur lance le téléchargement.
- ScreenScraper est cité comme source dans l'application.
- Nom du logiciel envoyé dans « softname » : EmberOS-<version> (la version en cours).

Merci beaucoup pour votre travail et pour ce service à la communauté.

Spider0407

---

## English

**Subject: Developer credentials request — Ember OS**

Hello,

I am developing **Ember OS**, a free and open-source Linux (Buildroot) system
for the Anbernic RG34XX handheld (Allwinner H700). It is a simple front end
that launches retro games through RetroArch, designed for the small 720x480
screen and for playing on a TV.

Source code: https://github.com/wilsonsamiano/emberos

I would like developer credentials (devid / devpassword) so that Ember OS
can fetch, when the user asks for it:

- game videos (preferably "video-normalized", for a small device),
- box art (box-2D) when it is missing from other sources,
- possibly names, release years, genres and player counts.

How it will work:

- Each user enters **their own ScreenScraper account** (ssid / sspassword);
  no shared account is built in.
- Lookups by the file's CRC/MD5 and by name, one thread by default (or as
  many as the user's account allows), respecting the quotas the API returns.
- Everything is cached on the SD card: each game is requested once, and
  only when the user starts the download.
- ScreenScraper is credited as the source in the app.
- Software name sent as "softname": EmberOS-<version> (the current version).

Thank you very much for your work and for this service to the community.

Spider0407

---

## Once approved: where the developer ID goes

The ID (devid and devpassword) must never be committed. `tools/ss-devid.sh`
puts it into builds from either:

- the environment: `SCREENSCRAPER_DEVID` and `SCREENSCRAPER_DEVPASSWORD`
  (GitHub Actions: repository secrets of the same names, passed as `env:`), or
- an untracked file `screenscraper-dev` at the top of the checkout
  (git-ignored), with the lines `devid=...` and `devpassword=...`.

The handheld build (post-build.sh) writes it to `/etc/ember/screenscraper-dev`,
`make install-desktop` to `share/ember/screenscraper-dev`. `ember-ss status`
says whether a build has it.
