"""Ajoute la facade MeshLink aux sources de device-ui (Meshtastic, GPL-3.0), commit 1c45ebc.
Usage : python appliquer.py <dossier device-ui> <copie d'origine des quatre fichiers modifies>"""
import sys, os, shutil
ui, orig = sys.argv[1:3]
here = os.path.dirname(os.path.abspath(__file__))
S = 'source/graphics/TFT/TFTView_320x240.cpp'; H = 'include/graphics/view/TFT/TFTView_320x240.h'; L = 'include/graphics/LGFX/LGFX_INDICATOR.h'
read = lambda p: open(p, encoding='utf8').read()
def patch(path, edits):
    s = read(os.path.join(orig, os.path.basename(path)))
    for a, b in edits:
        assert s.count(a) == 1, (s.count(a), a)
        s = s.replace(a, b)
    out = os.path.join(ui, path)
    if read(out) != s: open(out, 'w', encoding='utf8', newline='\n').write(s)
def after(a, b): return (a, a + b)
patch(H, [after('  private:\n    // view creation only via ViewFactory\n', '    friend struct FaceHost; // MeshLink\n    void faceInit(void);\n    void faceLoop(void);\n    void faceSent(uint32_t to, uint8_t ch, const char *msg);\n    void faceTime(uint32_t t);\n')])
# Le pilote tactile repond « oui » meme sans doigt, avec des coordonnees jamais remplies : faux appuis
patch(L, [('        TOUCHINFO ti;\n\n        if (bbct.getSamples(&ti)) {', '        TOUCHINFO ti = {}; // MeshLink\n\n        if (bbct.getSamples(&ti) && ti.count > 0) {')])
# La position contenue dans une reponse a notre demande etait ignoree
patch('source/graphics/common/ViewController.cpp', [after('            // if "to" is our node then this is a reply to a requestPosition request\n            if (p.to == myNodeNum) {\n                view->handlePositionResponse(p.from, p.decoded.request_id, p.rx_rssi, p.rx_snr, p.hop_limit == p.hop_start);\n', '''                if (p.from != myNodeNum && (position.latitude_i || position.longitude_i)) // MeshLink
                    view->updatePosition(p.from, position.latitude_i, position.longitude_i, position.altitude,
                                         position.sats_in_view, position.precision_bits);
''')])
N = 'void TFTView_320x240::'
patch(S, [
    after('#include "util/ILog.h"\n', '#include "../../radioface/RadioFace.h" // MeshLink\nstatic RadioFace *mlFace = nullptr;\nstatic uint32_t mlFrom = 0; // station dont la position vient d\'etre recue\n'),
    after('    state = MeshtasticView::eInitDone;\n', '    faceInit();\n'),
    after(N + 'task_handler(void)\n{\n    MeshtasticView::task_handler();\n', '    if (mlFace) faceLoop();\n'),
    after(N + 'requestSetup(void)\n{\n', '    if (mlFace) { // premiere mise en service : region a choisir\n        mlFace->show(RadioFace::Classic);\n        lv_screen_load(objects.main_screen);\n    }\n'),
    after('    controller->sendTextMessage(to, ch, hopLimit, actTime, requestId, usePkc, msg);\n', '    faceSent(to, ch, msg);\n'),
    after('               role);\n    while (nodeCount >= MAX_NUM_NODES_VIEW) {\n        purgeNode(nodeNum);\n    }\n', '    if (mlFace) mlFace->setNode(nodeNum, userShort, userLong, lastHeard);\n'),
    after(N + 'setMyInfo(uint32_t nodeNum)\n{\n    ownNode = nodeNum;\n', '    if (mlFace) mlFace->setOwn(nodeNum);\n'),
    after(N + 'updateNode(uint32_t nodeNum, uint8_t ch, const meshtastic_User &cfg)\n{\n', '    if (mlFace) mlFace->setNode(nodeNum, cfg.short_name, cfg.long_name, 0);\n'),
    after(N + 'updatePosition(uint32_t nodeNum, int32_t lat, int32_t lon, int32_t alt, uint32_t sats, uint32_t precision)\n{\n', '    if (mlFace) mlFace->setPosition(nodeNum, lat, lon);\n    mlFrom = nodeNum;\n'),
    after(N + 'updateTime(uint32_t timeVal)\n{\n', '    faceTime(timeVal);\n'),
    after(N + 'handleTextMessageResponse(uint32_t channelOrNode, const uint32_t id, bool ack, bool err)\n{\n', '    if (mlFace) mlFace->sentStatus(!err);\n'),
    after(N + 'packetReceived(const meshtastic_MeshPacket &p)\n{\n    MeshtasticView::packetReceived(p);\n', '    if (mlFace) mlFace->packet(p.from, p.rx_rssi, p.rx_snr, p.via_mqtt);\n'),
    after('    db.channel[ch.index] = ch;\n', '    if (mlFace) mlFace->setChannel(ch.index, ch.settings.name, ch.role != meshtastic_Channel_Role_DISABLED);\n'),
    after('ILOG_DEBUG("newMessage: from:0x%08x, to:0x%08x, ch:%d, time:%d", from, to, ch, msgTime);\n', '    if (mlFace) mlFace->message(from, to, ch, msgTime, msg, restore);\n'),
    after(N + 'restoreMessage(const LogMessage &msg)\n{\n', '''    if (mlFace && msg.from == ownNode && !msg.trashFlag) {
        std::string t((const char *)msg.bytes, msg._size);
        mlFace->message(ownNode, msg.to, msg.ch, msg.time, t.c_str(), true);
        mlFace->sentStatus(msg.status != LogMessage::eFailed);
    }
'''),
    # Page d'attente du Bluetooth : dire comment en sortir
    ('        lv_label_set_text(objects.meshtastic_url, _(">> Programming mode <<"));\n', '        lv_label_set_text(objects.meshtastic_url, "Bluetooth en marche.\\nPour revenir : gardez le doigt\\nsur le logo bleu."); // MeshLink\n        lv_obj_set_style_text_align(objects.meshtastic_url, LV_TEXT_ALIGN_CENTER, 0);\n'),
    ('    ILOG_DEBUG("action_on_boot_screen_displayed()");\n}\n}\n\n#endif', '    ILOG_DEBUG("action_on_boot_screen_displayed()");\n}\n}\n\n#include "../../radioface/FaceHost.inc" // MeshLink\n#endif'),
])
dst = os.path.join(ui, 'source', 'radioface'); os.makedirs(dst, exist_ok=True)
for f in os.listdir(here + '/radioface'):
    if f.endswith(('.c', '.cpp', '.h', '.inc')):
        a, b = os.path.join(here, 'radioface', f), os.path.join(dst, f)
        if not os.path.exists(b) or open(a, 'rb').read() != open(b, 'rb').read(): shutil.copyfile(a, b)
print('facade ajoutee')
