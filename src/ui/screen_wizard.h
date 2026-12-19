#pragma once
#include "app/app.h"
#include "theme.h"
#include "guitar_view.h"

#include <string>

namespace ff {

class WizardScreen : public Screen {
public:
    explicit WizardScreen(App& app);
    ~WizardScreen() override { delete fxList_; delete modeList_; }
    void build() override;
    void tick() override;
    void onKey(uint32_t key) override;
    std::string helpText() const override;

private:
    void refresh();
    void buildFlash();
    void buildInputs();
    void buildTilt();
    void buildLights();
    void buildModes();
    void buildFinish();

    void keyFlash(uint32_t key);
    void keyInputs(uint32_t key);
    void keyTilt(uint32_t key);
    void keyLights(uint32_t key);
    void keyModes(uint32_t key);
    void keyFinish(uint32_t key);

    void startMapping(int startIdx);
    void mappingTick();
    void advanceMapping();
    void startTiltCapture();
    void tiltCaptureComplete();
    void finishTiltConfig(double level[3], double tilted[3], int axis);
    std::string tiltIntroStatus() const;
    void updateFlashLive();
    void updateTiltLive();

    int step_ = 0;

    // Flash
    int flashFocus_ = 0;
    DeviceState flashLastState_ = DeviceState::Disconnected;
    std::string flashLastMessage_;
    lv_obj_t* flashPct_ = nullptr;
    lv_obj_t* flashStage_ = nullptr;
    lv_obj_t* flashBarFill_ = nullptr;
    int flashBarW_ = 0;

    // Inputs
    int mapView_ = 0; // 0 overview, 1 mapping, 2 done
    int inputFocus_ = 0;
    int mapIdx_ = 0;
    int mapWaitReleasePin_ = -1;
    bool mapConflictWait_ = false;
    uint32_t mapPrevMask_ = 0;
    std::string mapError_;
    lv_obj_t* mapPrompt_ = nullptr;
    lv_obj_t* mapSub_ = nullptr;
    lv_obj_t* mapDot_ = nullptr;
    lv_obj_t* mapFooter_ = nullptr;
    lv_obj_t* mapCellName_[9] = {};
    lv_obj_t* mapCellVal_[9] = {};

    // Tilt
    int calPhase_ = 0; // 0 intro, 1 level, 2 tilted, 3 done, 4 error
    int calErrorCode_ = 0;
    int calAxis_ = -1;
    int calFocus_ = 0;
    int calSamples_ = 0;
    uint64_t calStartMs_ = 0;
    uint64_t calLastSampleMs_ = 0;
    double calSum_[3] = {0, 0, 0};
    double calLevel_[3] = {0, 0, 0};
    double calTilted_[3] = {0, 0, 0};
    double calRange_ = 0;
    int calDetectStartMs_ = 0;
    uint64_t calDetectMs_ = 0;
    bool calConfigApplied_ = false;
    lv_obj_t* calStatus_ = nullptr;
    lv_obj_t* calSub_ = nullptr;
    lv_obj_t* calRaw_ = nullptr;
    lv_obj_t* calBarFill_ = nullptr;
    int calBarW_ = 0;
    int calBarX_ = 0;
    lv_obj_t* tiltLiveFill_ = nullptr;
    int tiltLiveW_ = 0;
    lv_obj_t* tiltStateLbl_ = nullptr;
    lv_obj_t* tiltMeterFill_ = nullptr;
    int tiltMeterW_ = 0;

    // Lights
    int lightsTab_ = 0;
    int lightSlot_ = 0;
    int lightFocus_ = 0;
    int lightPresets_[5] = {0, 1, 2, 3, 4};
    ui::MenuList* fxList_ = nullptr;
    int fxIndex_ = 0;

    // Modes
    ui::MenuList* modeList_ = nullptr;
    lv_obj_t* modeDesc_ = nullptr;
    int modeSelected_ = 0;

    // Finish
    int finishFocus_ = 0;
};

} // namespace ff
