#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/ui/TextInput.hpp>
#include <matjson.hpp>

using namespace geode::prelude;

// Cole sua chave gratuita do Google AI Studio aqui:
const std::string GEMINI_API_KEY = "COLE_SUA_CHAVE_API_AQUI";

class GeminiEditorPopup : public geode::Popup<> {
protected:
    TextInput* m_promptInput = nullptr;
    CCLabelBMFont* m_statusLabel = nullptr;
    EventListener<web::WebTask> m_listener;

    bool setup() override {
        this->setTitle("Gemini Level Creator");

        auto winSize = m_mainLayer->getContentSize();

        // Campo de texto para o usuário digitar o pedido
        m_promptInput = TextInput::create(300.f, "Ex: Crie uma escada com 5 blocos...");
        m_promptInput->setPosition({winSize.width / 2, winSize.height / 2 + 15.f});
        m_mainLayer->addChild(m_promptInput);

        // Texto de status (carregando, erro, sucesso)
        m_statusLabel = CCLabelBMFont::create("Digite o que deseja criar no editor.", "bigFont.fnt");
        m_statusLabel->setScale(0.35f);
        m_statusLabel->setPosition({winSize.width / 2, winSize.height / 2 - 20.f});
        m_mainLayer->addChild(m_statusLabel);

        // Botão de Gerar
        auto btnSprite = ButtonSprite::create("Gerar Blocos", "goldFont.fnt", "GJ_button_01.png", 0.8f);
        auto generateBtn = CCMenuItemSpriteExtra::create(
            btnSprite, this, menu_selector(GeminiEditorPopup::onGenerate)
        );
        generateBtn->setPosition({winSize.width / 2, 35.f});

        auto menu = CCMenu::create();
        menu->setPosition({0, 0});
        menu->addChild(generateBtn);
        m_mainLayer->addChild(menu);

        // Configura o ouvinte para quando a API do Gemini responder
        m_listener.bind([this](web::WebTask::Event* e) {
            if (web::WebResponse* res = e->getValue()) {
                if (!res->ok()) {
                    m_statusLabel->setString("Erro ao conectar com o Gemini!");
                    return;
                }

                auto jsonRes = res->json();
                if (!jsonRes) {
                    m_statusLabel->setString("Erro ao ler resposta da IA.");
                    return;
                }

                auto data = jsonRes.unwrap();
                // Extrai o texto gerado pelo Gemini
                std::string aiText = data["candidates"][0]["content"]["parts"][0]["text"].asString().unwrapOr("");

                // Limpa quebras de linha ou espaços extras que a IA possa mandar
                aiText.erase(std::remove(aiText.begin(), aiText.end(), '\n'), aiText.end());
                aiText.erase(std::remove(aiText.begin(), aiText.end(), '\r'), aiText.end());

                if (aiText.empty() || aiText.find(',') == std::string::npos) {
                    m_statusLabel->setString("A IA nao retornou blocos validos.");
                    return;
                }

                // Coloca os objetos direto no Editor do Geometry Dash
                if (auto editor = LevelEditorLayer::get()) {
                    editor->createObjectsFromString(aiText, true, true);
                    m_statusLabel->setString("Blocos criados no editor!");
                    Notification::create("Nivel gerado pelo Gemini!", NotificationIcon::Success)->show();
                    this->onClose(nullptr);
                }
            } else if (e->isCancelled()) {
                m_statusLabel->setString("Pedido cancelado.");
            }
        });

        return true;
    }

    void onGenerate(CCObject*) {
        std::string userPrompt = m_promptInput->getString();
        if (userPrompt.empty()) {
            FLAlertLayer::create("Aviso", "Escreva o que voce quer que o Gemini crie!", "OK")->show();
            return;
        }

        if (GEMINI_API_KEY == "COLE_SUA_CHAVE_API_AQUI") {
            FLAlertLayer::create("Erro", "Voce precisa colocar sua chave da API do Gemini no codigo!", "OK")->show();
            return;
        }

        m_statusLabel->setString("Pensando e criando blocos...");

        // Instrução para forçar o Gemini a responder apenas no formato de objetos do GD
        std::string fullPrompt =
            "Voce e um gerador de objetos do Geometry Dash. "
            "Responda APENAS com a string crua de objetos separados por ponto e virgula, sem texto, sem markdown e sem explicacoes. "
            "Formato: 1,<ObjectID>,2,<PosX>,3,<PosY>; "
            "IDs uteis: 1=bloco padrao, 8=espinho, 35=pad amarelo, 36=orb amarela. "
            "Cada bloco tem 30 unidades de tamanho. Comece em X=300, Y=15. "
            "Pedido do usuario: " + userPrompt;

        // Monta o JSON exigido pela API do Gemini
        matjson::Value part = matjson::makeObject({
            {"text", fullPrompt}
        });

        matjson::Value content = matjson::makeObject({
            {"parts", matjson::Value::array({part})}
        });

        matjson::Value body = matjson::makeObject({
            {"contents", matjson::Value::array({content})}
        });

        std::string url = "https://generativelanguage.googleapis.com/v1beta/models/gemini-2.5-flash:generateContent?key=" + GEMINI_API_KEY;

        web::WebRequest req = web::WebRequest();
        req.header("Content-Type", "application/json");
        req.bodyJSON(body);

        m_listener.setFilter(req.post(url));
    }

public:
    static GeminiEditorPopup* create() {
        auto ret = new GeminiEditorPopup();
        if (ret && ret->initAnchored(360.f, 180.f)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

// Modifica a interface do Editor de Níveis para adicionar o botão
class $modify(GeminiEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        // Usa uma estrela azul do próprio jogo (se quiser usar um PNG do Gemini, troque abaixo)
        auto btnSprite = CircleButtonSprite::createWithSpriteFrameName(
            "GJ_starsIcon_001.png", 1.f, CircleBaseColor::Blue, CircleBaseSize::Small
        );

        auto geminiBtn = CCMenuItemSpriteExtra::create(
            btnSprite, this, menu_selector(GeminiEditorUI::onGeminiButton)
        );
        geminiBtn->setID("gemini-ai-button"_spr);

        // Adiciona o botão na barra lateral do editor
        if (auto menu = this->getChildByID("editor-buttons-menu")) {
            menu->addChild(geminiBtn);
            menu->updateLayout();
        } else {
            auto customMenu = CCMenu::create();
            customMenu->setPosition({30.f, 150.f});
            customMenu->addChild(geminiBtn);
            this->addChild(customMenu);
        }

        return true;
    }

    void onGeminiButton(CCObject*) {
        GeminiEditorPopup::create()->show();
    }
};
