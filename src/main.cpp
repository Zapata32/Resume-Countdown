#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <fstream>

using namespace geode::prelude;

class $modify(MyPauseLayer, PauseLayer) {

    struct Fields {
        int counter = 0;
        bool running = false;
        bool allowResume = false;
        CCLabelBMFont* label = nullptr;
        CCObject* sender = nullptr;
    };

    // ---------------------------------------------
    // PRECARGAR SONIDOS (evita el delay de carga/decodificación)
    // ---------------------------------------------
    void preloadSounds() {
        std::string tickFile = Mod::get()->getSettingValue<std::string>("tick-sound");
        std::string goFile = Mod::get()->getSettingValue<std::string>("go-sound");

        if (!tickFile.empty()) {
            auto path = (Mod::get()->getResourcesDir() / tickFile).string();
            std::ifstream file(path);
            if (file.good()) {
                FMODAudioEngine::sharedEngine()->preloadEffect(path);
            }
        }
        if (!goFile.empty()) {
            auto path = (Mod::get()->getResourcesDir() / goFile).string();
            std::ifstream file(path);
            if (file.good()) {
                FMODAudioEngine::sharedEngine()->preloadEffect(path);
            }
        }
    }

    // ---------------------------------------------
    // REPRODUCIR SONIDOS DE FORMA SEGURA
    // ---------------------------------------------
    void playTickSound() {
        std::string soundFile = Mod::get()->getSettingValue<std::string>("tick-sound");
        if (soundFile.empty()) return;

        auto path = Mod::get()->getResourcesDir() / soundFile;
        std::ifstream file(path.string());
        if (!file.good()) return;

        FMODAudioEngine::sharedEngine()->playEffect(path.string().c_str());

        // Forzar que el canal de efectos no quede congelado por la pausa del juego
        FMODAudioEngine::sharedEngine()->resumeAllEffects();
    }

    void playGoSound() {
        std::string soundFile = Mod::get()->getSettingValue<std::string>("go-sound");
        if (soundFile.empty()) return;

        auto path = Mod::get()->getResourcesDir() / soundFile;
        std::ifstream file(path.string());
        if (!file.good()) return;

        FMODAudioEngine::sharedEngine()->playEffect(path.string().c_str());

        // Forzar que el canal de efectos no quede congelado por la pausa del juego
        FMODAudioEngine::sharedEngine()->resumeAllEffects();
    }

    // ---------------------------------------------
    // BOTÓN REANUDAR
    // ---------------------------------------------
    void onResume(CCObject * sender) {
        if (!Mod::get()->getSettingValue<bool>("enabled-countdown")) {
            PauseLayer::onResume(sender);
            return;
        }

        if (m_fields->allowResume) {
            m_fields->allowResume = false;
            PauseLayer::onResume(sender);
            return;
        }

        if (m_fields->running) return;

        // --- PRECARGAR SONIDOS ANTES DE ARRANCAR EL COUNTDOWN ---
        preloadSounds();

        m_fields->running = true;

        int customSeconds = Mod::get()->getSettingValue<int64_t>("countdown-seconds");
        if (customSeconds < 1) customSeconds = 1;
        if (customSeconds > 10) customSeconds = 10;

        m_fields->counter = customSeconds;
        m_fields->sender = sender;

        this->setVisible(false);

        auto size = CCDirector::sharedDirector()->getWinSize();
        float baseScale = Mod::get()->getSettingValue<float>("timer-scale");

        // Crear etiqueta con la fuente clásica bigFont.fnt
        auto label = CCLabelBMFont::create(std::to_string(m_fields->counter).c_str(), "bigFont.fnt");
        label->setPosition(ccp(size.width / 2, size.height / 2));
        label->setScale(baseScale);

        ccColor3B customColor = Mod::get()->getSettingValue<ccColor3B>("countdown-color");
        label->setColor(customColor);

        this->getParent()->addChild(label, 9999);
        m_fields->label = label;

        // --- DISPARO INICIAL SIN RETRASO ---
        playTickSound();
        label->runAction(CCSequence::create(
            CCScaleTo::create(0.08f, baseScale * 1.2f),
            CCScaleTo::create(0.08f, baseScale),
            nullptr
        ));

        // Programar el temporizador exactamente a intervalos de 1 segundo
        this->schedule(schedule_selector(MyPauseLayer::tick), 1.0f);
    }

    // ---------------------------------------------
    // TICK CADA SEGUNDO
    // ---------------------------------------------
    void tick(float dt) {
        m_fields->counter--;
        float baseScale = Mod::get()->getSettingValue<float>("timer-scale");

        if (m_fields->counter > 0) {
            // Reproducir sonido y actualizar texto de manera totalmente síncrona
            playTickSound();

            m_fields->label->setString(
                std::to_string(m_fields->counter).c_str()
            );

            m_fields->label->runAction(CCSequence::create(
                CCScaleTo::create(0.08f, baseScale * 1.2f),
                CCScaleTo::create(0.08f, baseScale),
                nullptr
            ));
        }
        else {
            // --- EL CONTADOR LLEGÓ A CERO (GO!) ---
            this->unschedule(schedule_selector(MyPauseLayer::tick));

            if (m_fields->label) {
                m_fields->label->removeFromParentAndCleanup(true);
                m_fields->label = nullptr;
            }

            showGoEffect();
        }
    }

    // ---------------------------------------------
    // EFECTO GO!
    // ---------------------------------------------
    void showGoEffect() {
        auto size = CCDirector::sharedDirector()->getWinSize();
        float baseScale = Mod::get()->getSettingValue<float>("timer-scale");

        auto goLabel = CCLabelBMFont::create("GO!", "bigFont.fnt");
        goLabel->setPosition(ccp(size.width / 2, size.height / 2));
        goLabel->setScale(0.1f * baseScale);
        goLabel->setOpacity(0);

        ccColor3B customColor = Mod::get()->getSettingValue<ccColor3B>("countdown-color");
        goLabel->setColor(customColor);

        this->getParent()->addChild(goLabel, 9999);

        // --- SONIDO DE GO! AL MISMO INSTANTE ---
        playGoSound();

        goLabel->runAction(CCSequence::create(
            CCSpawn::create(
                CCScaleTo::create(0.12f, baseScale * 1.3f),
                CCFadeIn::create(0.06f),
                nullptr
            ),
            CCScaleTo::create(0.06f, baseScale),
            CCDelayTime::create(0.2f),
            CCSpawn::create(
                CCScaleTo::create(0.12f, 0.0f),
                CCFadeOut::create(0.12f),
                nullptr
            ),
            CCCallFunc::create(this, callfunc_selector(MyPauseLayer::finishCountdown)),
            nullptr
        ));
    }

    // ---------------------------------------------
    // FINALIZAR COUNTDOWN Y REANUDAR NIVEL
    // ---------------------------------------------
    void finishCountdown() {
        m_fields->running = false;
        m_fields->allowResume = true;

        PauseLayer::onResume(m_fields->sender);
    }
};