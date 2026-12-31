// SPDX-License-Identifier: GPL-3.0-or-later
#include "catalog.h"

using namespace Qt::StringLiterals;

// What people call it when they don't know the name that Plasma gave it. The words that the modules bring
// are searched too, so only what is missing there is here.
static constexpr struct {
    const char16_t *id, *words;
} Table[] = {
    {u"quick", u"theme,appearance,dark mode,light mode,night,accent,color,background,wallpaper,bar,dock,island,panel,taskbar,waldrich,"
               "rápido,tema,aparência,modo escuro,modo claro,cor de destaque,cores,papel de parede,plano de fundo,barra,doca,ilha,painel,"
               "apariencia,modo oscuro,color de acento,colores,fondo de pantalla,isla,muelle"},
    {u"wifi", u"wi-fi,wifi,network,internet,wireless,cable,ethernet,lan,password of the wifi,wifi password,share wifi,qr code,hotspot,"
              "rede,rede sem fio,internet,cabo,cabo de rede,senha do wifi,compartilhar wifi,código qr,conexão,"
              "red,red inalámbrica,cable,contraseña del wifi,compartir wifi,código qr,conexión"},
    {u"bluetooth", u"bluetooth,headphones,headset,earbuds,wireless mouse,wireless keyboard,pair,"
                   "fone,fone de ouvido,fone sem fio,caixa de som,parear,emparelhar,dispositivos sem fio,"
                   "auriculares,cascos,altavoz,emparejar,vincular,dispositivos inalámbricos"},
    {u"keyboard", u"keyboard,layout,accents,key repeat,num lock,input method,chinese,japanese,korean,fcitx,ibus,"
                  "teclado,layout do teclado,acentos,abnt2,cedilha,repetição,método de entrada,chinês,japonês,coreano,idioma do teclado,"
                  "distribución del teclado,eñe,repetición,método de entrada,chino,japonés"},
    {u"mouse", u"mouse,touchpad,trackpad,pointer speed,scroll,scrolling,natural scrolling,left handed,tap to click,right click,"
               "rato,velocidade do mouse,rolagem,rolar,canhoto,toque,clique,clique direito,botão direito,"
               "ratón,panel táctil,velocidad del ratón,desplazamiento,zurdo,clic,clic derecho,tocar para hacer clic"},
    {u"tablet", u"graphics tablet,drawing tablet,pen,stylus,wacom,xp-pen,huion,pressure,"
                "mesa digitalizadora,mesa gráfica,caneta,pressão,"
                "tableta gráfica,lápiz,presión"},
    {u"displays", u"display,screen,screens,monitor,monitors,external monitor,second screen,projector,tv,resolution,scale,refresh rate,hertz,rotate,mirror,main screen,hdr,vrr,color profile,icc,night light,blue light,"
                  "tela,telas,monitor externo,segunda tela,projetor,resolução,escala,taxa de atualização,girar a tela,espelhar,tela principal,perfil de cor,luz noturna,luz azul,"
                  "pantalla,pantallas,segunda pantalla,proyector,resolución,frecuencia,girar la pantalla,duplicar la pantalla,pantalla principal,perfil de color,luz nocturna"},
    {u"power", u"energy,battery,battery health,sleep,suspend,screen off,lid,power button,power profile,performance,power saver,charge limit,plugged in,"
               "energia,bateria,saúde da bateria,economia de energia,suspender,dormir,apagar a tela,desligar a tela,tampa,botão de desligar,desempenho,limite de carga,tomada,"
               "energía,batería,salud de la batería,ahorro de energía,apagar la pantalla,tapa,botón de encendido,rendimiento,límite de carga,enchufado"},
    {u"kcm_wallpaper", u"desktop picture,papel de parede,plano de fundo,imagem de fundo,fondo de pantalla,imagen de fondo"},
    {u"kcm_colors", u"cores,cor de destaque,modo escuro,modo claro,colores,color de acento,modo oscuro"},
    {u"kcm_kscreen", u"external monitor,projector,resolution,refresh rate,tela,monitor externo,projetor,resolução,escala,taxa de atualização,segunda tela,girar a tela,"
                    "pantalla,proyector,resolución,frecuencia,segunda pantalla,girar la pantalla,hdr,4k"},
    {u"kcm_nightlight", u"blue light,eyes,luz azul,luz noturna,cansaço dos olhos,luz nocturna,cansancio visual,filtro"},
    {u"kcm_pulseaudio", u"loudspeaker,headset,som,áudio,volume,alto-falante,caixa de som,fone de ouvido,microfone,sonido,altavoz,auriculares,volumen,micrófono"},
    {u"kcm_networkmanagement", u"internet,wifi,password of the wifi,vpn,rede,rede sem fio,senha do wifi,cabo de rede,conexão,red,red inalámbrica,contraseña del wifi,conexión"},
    {u"kcm_bluetooth", u"wireless headphones,pair,parear,emparelhar,fone sem fio,dispositivos sem fio,emparejar,vincular,auriculares inalámbricos"},
    {u"kcm_powerdevilprofilesconfig", u"battery,energy,sleep,suspend,lid,bateria,energia,economia de energia,suspender,hibernar,tampa,brilho,batería,energía,ahorro de energía,tapa,brillo"},
    {u"kcm_keyboard", u"accents,layout,abnt2,teclado,acentos,layout do teclado,idioma do teclado,distribución del teclado,cedilha,eñe"},
    {u"kcm_keys", u"hotkeys,key combination,atalhos,atalhos de teclado,teclas de atalho,atajos,atajos de teclado,combinación de teclas"},
    {u"kcm_mouse", u"pointer speed,scroll wheel,left handed,rato,velocidade do mouse,roda do mouse,canhoto,ratón,velocidad del ratón,zurdo"},
    {u"kcm_touchpad", u"trackpad,two fingers,rolagem,toque,dois dedos,panel táctil,desplazamiento,dos dedos"},
    {u"kcm_tablet", u"wacom,xp-pen,huion,stylus,pressure,mesa digitalizadora,caneta,pressão,tableta gráfica,lápiz,presión"},
    {u"kcm_users", u"account,password,photo,conta,contas,senha,trocar a senha,foto,usuário,cuenta,cuentas,contraseña,cambiar la contraseña,usuario"},
    {u"kcm_kaccounts", u"google,nextcloud,email account,contas online,conta do google,cuentas en línea,cuenta de google"},
    {u"kcm_updates", u"upgrade,atualização,atualizar,atualizações,actualización,actualizar,actualizaciones"},
    {u"kcm_componentchooser", u"browser,mail,navegador padrão,programas padrão,aplicativos padrão,e-mail,navegador predeterminado,programas predeterminados,correo"},
    {u"kcm_filetypes", u"open with,extension,abrir com,extensão,tipos de arquivo,abrir con,extensión,tipos de archivo"},
    {u"kcm_autostart", u"start with the computer,startup apps,iniciar com o computador,inicialização,programas ao iniciar,iniciar con el equipo,inicio automático,programas al iniciar"},
    {u"kcm_notifications", u"do not disturb,popups,avisos,notificações,não perturbe,notificaciones,no molestar"},
    {u"kcm_fonts", u"text size,bigger letters,letra,letras maiores,tamanho do texto,tamanho da letra,fonte,letras más grandes,tamaño del texto,tamaño de la letra,fuente"},
    {u"kcm_fontinst", u"install a font,instalar fonte,instalar fuente"},
    {u"kcm_clock", u"date,hour,time zone,data,hora,relógio,fuso horário,fecha,reloj,zona horaria"},
    {u"kcm_regionandlang", u"translate,idioma,língua,moeda,formato da data,traduzir,lengua,moneda,formato de la fecha,país"},
    {u"kcm_spellchecking", u"dictionary,corretor ortográfico,dicionário,corrector ortográfico,diccionario"},
    {u"kcm_screenlocker", u"password when waking up,bloquear a tela,tela de bloqueio,senha ao acordar,bloquear la pantalla,pantalla de bloqueo"},
    {u"kcm_plasmalogin", u"tela de entrada,tela de login,entrar,pantalla de inicio de sesión"},
    {u"kcm_sddm", u"tela de entrada,tela de login,entrar,pantalla de inicio de sesión"},
    {u"kcm_printer_manager", u"scanner,impressora,imprimir,impresora"},
    {u"kcm_firewall", u"porta,bloquear programa,puerto,bloquear,cortafuegos"},
    {u"kcm_proxy", u"servidor proxy"},
    {u"kcm_access", u"blind,deaf,screen reader,big cursor,acessibilidade,leitor de tela,cego,surdo,accesibilidad,lector de pantalla,ciego,sordo"},
    {u"kcm_animations", u"slow,fast,reduce motion,animações,velocidade,reduzir movimento,animaciones,velocidad,reducir movimiento"},
    {u"kcm_lookandfeel", u"tema global,aparência,apariencia"},
    {u"kcm_icons", u"ícones,iconos"},
    {u"kcm_cursortheme", u"big pointer,cursor,seta do mouse,ponteiro,puntero,flecha del ratón"},
    {u"kcm_kwin_virtualdesktops", u"spaces,áreas de trabalho,espaços,escritorios virtuales,espacios"},
    {u"kcm_kwinscreenedges", u"hot corners,cantos da tela,esquinas de la pantalla,bordes de la pantalla"},
    {u"kcm_kwintabbox", u"alt tab,trocar de janela,cambiar de ventana"},
    {u"kcm_kwindecoration", u"close button,title bar,barra de título,botões da janela,botones de la ventana"},
    {u"kcm_kwinoptions", u"focus,janelas,comportamento das janelas,ventanas,comportamiento de las ventanas"},
    {u"kcm_baloofile", u"indexing,busca de arquivos,procurar arquivos,búsqueda de archivos,buscar archivos"},
    {u"kcm_plasmasearch", u"launcher,busca,pesquisa,búsqueda"},
    {u"kcm_krdpserver", u"rdp,remote access,control from another computer,acesso remoto,área de trabalho remota,acceso remoto,escritorio remoto"},
    {u"kcm_kup", u"cópia de segurança,copia de seguridad,respaldo"},
    {u"kcm_device_automounter", u"pen drive,usb stick,pendrive,montar,disco externo,memoria usb"},
    {u"kcm_gamecontroller", u"xbox,playstation,controle,joystick,jogos,mando,juegos"},
    {u"kcm_about-distro", u"computer,processor,graphics card,memory,sobre o computador,processador,placa de vídeo,memória,versão,acerca del equipo,procesador,tarjeta gráfica,memoria,versión"},
    {u"kcm_recentFiles", u"history,histórico,arquivos recentes,limpar,historial,archivos recientes,borrar"},
    {u"kcm_feedback", u"telemetry,privacy,telemetria,privacidade,telemetría,privacidad"},
    {u"kcm_workspace", u"double click to open,um clique,clique duplo,un clic,doble clic"},
    {u"kcm_soundtheme", u"sons do sistema,sonidos del sistema"},
    {u"kcm_desktoppaths", u"downloads folder,pasta de downloads,documentos,carpeta de descargas"},
};

const QHash<QString, QStringList> &otherWords()
{
    static const QHash<QString, QStringList> all = [] {
        QHash<QString, QStringList> out;
        for (const auto &[id, words] : Table)
            out.insert(QString::fromUtf16(id), QString::fromUtf16(words).split(u','));
        return out;
    }();
    return all;
}
