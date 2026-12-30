// UTF-8. Language codes persist in the setup INI.
typedef struct {
    const wchar_t *code,*name,*title,*language,*files,*browse,*log,*copy,*copied,
        *start,*play,*open,*ready,*running,*done,*failed,*quit_q,*longpath,*idle,*auto_cc,*download_q,
        *label[NF],*need[NF],*steps[5];
} Text;
static const Text languages[] = {
    {
        L"pt", L"Português (Brasil)", L"Instalação  ·  Radiata Stories", L"Idioma", L"Arquivos e pastas", L"Procurar", L"Registro", L"Copiar", L"Copiado", L"Instalar", L"Jogar", L"Abrir pasta", L"Pronto para instalar", L"Instalando…", L"Instalação concluída", L"Falha na instalação. Confira o registro.", L"Interromper a instalação e fechar?", L"Caminho muito longo.",
        L"A instalação usa a sua própria cópia do jogo (ISO americana, SLUS-21262) e compila o código neste computador. A compilação é demorada.\r\n\r\nA ISO não é copiada: deixe-a no mesmo lugar para jogar.",
        L"vazio: usa o MinGW",
        L"Baixar o compilador MinGW (cerca de 250 MB, não precisa de instalação)? Ele é usado só nesta instalação e apagado no fim.",
        {L"Jogo  (ISO americana)", L"Compilador  (g++.exe, opcional)", L"Pasta de instalação"},
        {L"Escolha a ISO do Radiata Stories.", L"", L"Escolha a pasta de instalação."},
        {L"Verificando os arquivos", L"Preparando o compilador", L"Extraindo e recompilando o jogo", L"Compilando", L"Instalando"}
    },
    {
        L"en", L"English", L"Setup  ·  Radiata Stories", L"Language", L"Files and folders", L"Browse", L"Build log", L"Copy", L"Copied", L"Install", L"Play", L"Open folder", L"Ready to install", L"Installing…", L"Installation complete", L"Installation failed. Check the log.", L"Stop installation and close?", L"Path too long.",
        L"The setup uses your own copy of the game (USA ISO, SLUS-21262) and compiles the code on this computer. Compiling takes a long time.\r\n\r\nThe ISO is not copied: keep it where it is to play.",
        L"empty: MinGW will be used",
        L"Download the MinGW compiler (about 250 MB, needs no installing)? It is used for this install only and deleted at the end.",
        {L"Game  (USA ISO)", L"Compiler  (g++.exe, optional)", L"Install folder"},
        {L"Choose the Radiata Stories ISO.", L"", L"Choose the install folder."},
        {L"Checking the files", L"Preparing the compiler", L"Extracting and recompiling the game", L"Compiling", L"Installing"}
    },
    {
        L"es", L"Español", L"Instalación  ·  Radiata Stories", L"Idioma", L"Archivos y carpetas", L"Buscar", L"Registro", L"Copiar", L"Copiado", L"Instalar", L"Jugar", L"Abrir carpeta", L"Listo para instalar", L"Instalando…", L"Instalación completada", L"Error de instalación. Revisa el registro.", L"¿Detener la instalación y cerrar?", L"Ruta demasiado larga.",
        L"La instalación usa tu propia copia del juego (ISO americana, SLUS-21262) y compila el código en este equipo. La compilación tarda bastante.\r\n\r\nLa ISO no se copia: déjala en su sitio para jugar.",
        L"vacío: se usará MinGW",
        L"¿Descargar el compilador MinGW (unos 250 MB, no necesita instalación)? Se usa solo en esta instalación y se borra al final.",
        {L"Juego  (ISO americana)", L"Compilador  (g++.exe, opcional)", L"Carpeta de instalación"},
        {L"Elige la ISO de Radiata Stories.", L"", L"Elige la carpeta de instalación."},
        {L"Comprobando los archivos", L"Preparando el compilador", L"Extrayendo y recompilando el juego", L"Compilando", L"Instalando"}
    },
    {
        L"fr", L"Français", L"Installation  ·  Radiata Stories", L"Langue", L"Fichiers et dossiers", L"Parcourir", L"Journal", L"Copier", L"Copié", L"Installer", L"Jouer", L"Ouvrir le dossier", L"Prêt à installer", L"Installation…", L"Installation terminée", L"Échec de l’installation. Voir le journal.", L"Arrêter l’installation et fermer ?", L"Chemin trop long.",
        L"L’installation utilise votre propre copie du jeu (ISO américaine, SLUS-21262) et compile le code sur cet ordinateur. La compilation est longue.\r\n\r\nL’ISO n’est pas copiée : laissez-la à sa place pour jouer.",
        L"vide : MinGW sera utilisé",
        L"Télécharger le compilateur MinGW (environ 250 Mo, sans installation) ? Il sert uniquement à cette installation et est supprimé à la fin.",
        {L"Jeu  (ISO américaine)", L"Compilateur  (g++.exe, facultatif)", L"Dossier d’installation"},
        {L"Choisissez l’ISO de Radiata Stories.", L"", L"Choisissez le dossier d’installation."},
        {L"Vérification des fichiers", L"Préparation du compilateur", L"Extraction et recompilation du jeu", L"Compilation", L"Installation"}
    },
    {
        L"de", L"Deutsch", L"Installation  ·  Radiata Stories", L"Sprache", L"Dateien und Ordner", L"Durchsuchen", L"Protokoll", L"Kopieren", L"Kopiert", L"Installieren", L"Spielen", L"Ordner öffnen", L"Bereit zur Installation", L"Installiere…", L"Installation abgeschlossen", L"Installation fehlgeschlagen. Siehe Protokoll.", L"Installation abbrechen und schließen?", L"Pfad zu lang.",
        L"Die Installation verwendet deine eigene Kopie des Spiels (US-ISO, SLUS-21262) und kompiliert den Code auf diesem Computer. Das Kompilieren dauert lange.\r\n\r\nDie ISO wird nicht kopiert: Lass sie zum Spielen an ihrem Platz.",
        L"leer: MinGW wird verwendet",
        L"MinGW-Compiler herunterladen (etwa 250 MB, ohne Installation)? Er wird nur für diese Installation benutzt und am Ende gelöscht.",
        {L"Spiel  (US-ISO)", L"Compiler  (g++.exe, optional)", L"Installationsordner"},
        {L"Wähle die ISO von Radiata Stories.", L"", L"Wähle den Installationsordner."},
        {L"Dateien werden geprüft", L"Compiler wird vorbereitet", L"Spiel wird entpackt und rekompiliert", L"Kompilieren", L"Installieren"}
    },
    {
        L"it", L"Italiano", L"Installazione  ·  Radiata Stories", L"Lingua", L"File e cartelle", L"Sfoglia", L"Registro", L"Copia", L"Copiato", L"Installa", L"Gioca", L"Apri cartella", L"Pronto per l’installazione", L"Installazione…", L"Installazione completata", L"Installazione non riuscita. Controlla il registro.", L"Interrompere l’installazione e chiudere?", L"Percorso troppo lungo.",
        L"L’installazione usa la tua copia del gioco (ISO americana, SLUS-21262) e compila il codice su questo computer. La compilazione richiede molto tempo.\r\n\r\nL’ISO non viene copiata: lasciala dov’è per giocare.",
        L"vuoto: verrà usato MinGW",
        L"Scaricare il compilatore MinGW (circa 250 MB, non richiede installazione)? Serve solo per questa installazione e alla fine viene eliminato.",
        {L"Gioco  (ISO americana)", L"Compilatore  (g++.exe, facoltativo)", L"Cartella di installazione"},
        {L"Scegli l’ISO di Radiata Stories.", L"", L"Scegli la cartella di installazione."},
        {L"Controllo dei file", L"Preparazione del compilatore", L"Estrazione e ricompilazione del gioco", L"Compilazione", L"Installazione"}
    },
    {
        L"ja", L"日本語", L"セットアップ  ·  Radiata Stories", L"言語", L"ファイルとフォルダー", L"参照", L"ログ", L"コピー", L"コピー済み", L"インストール", L"プレイ", L"フォルダーを開く", L"インストールの準備完了", L"インストール中…", L"インストールが完了しました", L"インストールに失敗しました。ログを確認してください。", L"インストールを中止して閉じますか？", L"パスが長すぎます。",
        L"お持ちのゲーム（北米版ISO、SLUS-21262）を使い、このコンピューターでコードをコンパイルします。コンパイルには時間がかかります。\r\n\r\nISOはコピーされません。プレイするには元の場所に置いたままにしてください。",
        L"空欄の場合は MinGW を使用",
        L"MinGW コンパイラ（約 250 MB、インストール不要）をダウンロードしますか？今回のインストールにのみ使用し、終了後に削除します。",
        {L"ゲーム（北米版ISO）", L"コンパイラ（g++.exe、任意）", L"インストール先フォルダー"},
        {L"Radiata Stories の ISO を選択してください。", L"", L"インストール先フォルダーを選択してください。"},
        {L"ファイルを確認中", L"コンパイラを準備中", L"ゲームを展開して再コンパイル中", L"コンパイル中", L"インストール中"}
    },
};
#define LANGS ((int)(sizeof languages / sizeof *languages))
static const Text *T = &languages[1];
