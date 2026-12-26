"""Black and white palette: the original night theme without colour, plus the exceptions below."""
import io, re, zipfile

EXCEPTIONS = """
111112 windowBg lightButtonBg msgFileOutBg msgFileOutBgSelected
f4f4f6 windowFg historyTextInFg
1c1c1e windowBgOver
29292c windowBgRipple
8e8e94 dialogsUnreadBgMutedActive msgInDateFg msgWaveformInInactiveSelected
  msgWaveformOutInactiveSelected
ffffff windowBoldFg windowBoldFgOver windowActiveTextFg activeLineFg lightButtonFg attentionButtonFgOver
  dialogsNameFgActive dialogsTextFgServiceActive dialogsVerifiedIconBgActive dialogsSentIconFgActive
  dialogsUnreadBgActive dialogsOnlineBadgeFg dialogsOnlineBadgeFgActive dialogsSentIconFg historyLinkInFg
  historyIconFgInverted historyUnreadBarFg historyPeerUserpicFg msgInServiceFg msgInServiceFgSelected
  msgServiceFg msgInReplyBarColor msgFileInBgOver msgFileInBgSelected historyFileOutIconFg
  historyFileOutIconFgSelected historyFileThumbIconFg historyFileThumbIconFgSelected msgWaveformInActive
  msgWaveformInActiveSelected historySendIconFg historySendIconFgOver historyReplyIconFg youtubePlayIconFg
  trayCounterBg settingsIconFg imageBgTransparent mediaviewMenuFg
f1f1f3 windowBgActive activeButtonBg dialogsUnreadBg
  dialogsVerifiedIconBg msgOutBg msgFileInBg
000000 windowFgActive activeButtonFg activeButtonFgOver titleBg titleBgActive
  dialogsVerifiedIconFgActive dialogsUnreadFgActive dialogsUnreadFg
  dialogsVerifiedIconFg introCoverTopBg historyTextOutFg historyTextOutFgSelected historyLinkOutFg
  historyLinkOutFgSelected historyFileNameOutFg historyFileNameOutFgSelected historyOutIconFg
  historyOutIconFgSelected historyCallArrowOutFg historyCallArrowOutFgSelected msgOutServiceFg
  msgOutServiceFgSelected msgOutReplyBarColor msgOutReplyBarSelColor msgFileThumbLinkOutFg
  msgFileThumbLinkOutFgSelected historyFileInIconFg historyFileInIconFgSelected msgWaveformOutActive
  msgWaveformOutActiveSelected trayCounterFg overviewCheckFgActive profileVerifiedCheckFg
dededf activeButtonBgOver
c6c6ca activeButtonBgRipple
55555a activeButtonSecondaryFg
1f1f21 lightButtonBgOver
2d2d30 lightButtonBgRipple
c8c8ce attentionButtonFg dialogsDraftFg callArrowMissedFg
232326 attentionButtonBgOver
303034 attentionButtonBgRipple
0f0f10 dialogsBg historyComposeAreaBg topBarBg
1a1a1c dialogsBgOver
2c2c30 dialogsBgActive
c4c4ca dialogsDateFgActive msgInDateFgSelected historyPeer5NameFg
d6d6da dialogsTextFgActive dialogsDraftFgActive msgInMonoFg
5b5b60 msgWaveformInInactive
3a3a3f dialogsRippleBgActive
202023 historyPeer1UserpicBg historyPeer2UserpicBg historyPeer3UserpicBg
  historyPeer4UserpicBg historyPeer5UserpicBg historyPeer6UserpicBg historyPeer7UserpicBg historyPeer8UserpicBg
141416 introCoverBottomBg
3a3a3e introCoverIconsFg msgOutDateFgSelected mediaOutFgSelected
ffffff40 introCoverPlaneTrace msgSelectOverlay historyScrollBarBg
77777c historySendingOutIconFg
1c1c1ecc historyUnreadBarBg msgServiceBg
18181a msgInBg
34343a msgInBgSelected
c2c2c8 msgOutBgSelected
ffffff50 msgStickerOverlay
00000000 msgInShadow msgOutShadow msgInShadowSelected msgOutShadowSelected
66666b msgOutDateFg mediaOutFg
3a3a3fcc msgServiceBgSelected
2b2b2e msgOutMonoFg
a9a9af msgWaveformOutInactive
0f0f10 historyPinnedBg historyReplyBg historyComposeButtonBg
ffffff30 botKbInlinePrimaryBg
000000b0 youtubePlayIconBg
ffffff70 historyScrollBarBgOver
ffffff10 historyScrollBg
ffffff18 historyScrollBgOver
e8e8eb historyPeer1NameFg
0a0a0b historyPeer1UserpicBg2 historyPeer2UserpicBg2 historyPeer3UserpicBg2 historyPeer4UserpicBg2
  historyPeer5UserpicBg2 historyPeer6UserpicBg2 historyPeer7UserpicBg2 historyPeer8UserpicBg2
cfcfd4 historyPeer2NameFg
b9b9bf historyPeer3NameFg
f5f5f7 historyPeer4NameFg
dadadf historyPeer6NameFg
aeaeb5 historyPeer7NameFg
d2d2d7 historyPeer8NameFg
242424f5 toastBg importantTooltipBg tooltipBg mediaviewSaveMsgBg
ffffff toastFg importantTooltipFg tooltipFg mediaviewSaveMsgFg radialFg stickerPanDeleteFg
  historyForwardChooseFg mediaviewControlFg mediaviewCaptionFg windowFgOver lightButtonFgOver
  titleButtonFgOver titleButtonFgActiveOver titleButtonCloseFgOver titleButtonCloseFgActiveOver
  menuIconFgOver boxTitleCloseFgOver sliderBgActive mediaPlayerActiveFg
dedede importantTooltipFgLink titleButtonFgActive titleButtonCloseFgActive titleFgActive
ababab titleButtonFg titleButtonCloseFg titleFg menuIconFg menuSubmenuArrowFg boxTitleCloseFg
  windowSubTextFg dialogsTextFg dialogsDateFg placeholderFg boxTitleAdditionalFg
cecece windowSubTextFgOver dialogsTextFgOver dialogsDateFgOver placeholderFgActive
000000 titleButtonBg titleButtonBgActive titleButtonCloseBg titleButtonCloseBgActive sideBarBadgeFg
333333 titleButtonBgOver titleButtonBgActiveOver
505050 titleButtonCloseBgOver titleButtonCloseBgActiveOver tooltipBorderFg
222222 filterInputInactiveBg
292929 filterInputActiveBg menuBgOver
777777 sliderBgInactive mediaPlayerInactiveFg checkboxFg
969696 dialogsUnreadBgMuted dialogsUnreadBgMutedOver dialogsUnreadBgOver
eaeaea boxTextFgGood boxTextFgError
000000 dialogsBg topBarBg sideBarBg sideBarTextFgActive sideBarIconFgActive
  dialogsNameFgActive dialogsVerifiedIconBgActive dialogsSentIconFgActive dialogsUnreadBgActive
  dialogsOnlineBadgeFgActive dialogsTextFgServiceActive dialogsChatIconFgActive
ffffff dialogsBgActive msgOutBg dialogsUnreadFgActive dialogsVerifiedIconFgActive dialogsUnreadBg
  dialogsOnlineBadgeFg sideBarBgActive sideBarBadgeBg
141416 dialogsBgOver
d8d8dc dialogsRippleBgActive
6a6a70 dialogsDateFgActive dialogsTextFgActive dialogsDraftFgActive dialogsSendingIconFgActive
  dialogsUnreadBgMutedActive dialogsScamFgActive
1a1a1c windowBg lightButtonBg
262629 windowBgOver lightButtonBgOver
333337 windowBgRipple lightButtonBgRipple
000000 boxDividerBg boxDividerFg
101012 dialogsBg
19191b sideBarBg
2b2b2e sideBarBgActive
1c1c1f dialogsBgOver
8e8e93 dialogsTextFg sideBarBadgeBgMuted historyUnreadBarFg historyStatusFg
a6a6ac sideBarTextFg sideBarIconFg historyComposeIconFg
1c1c1e historyComposeAreaBg historyReplyBg historyPinnedBg historyComposeButtonBg filterInputInactiveBg
222224 filterInputActiveBg
262629 msgInBg
3a3a40 msgInBgSelected
2e2e32 historyPeer1UserpicBg historyPeer2UserpicBg historyPeer3UserpicBg historyPeer4UserpicBg
  historyPeer5UserpicBg historyPeer6UserpicBg historyPeer7UserpicBg historyPeer8UserpicBg
0e0e10 historyPeer1UserpicBg2 historyPeer2UserpicBg2 historyPeer3UserpicBg2 historyPeer4UserpicBg2
  historyPeer5UserpicBg2 historyPeer6UserpicBg2 historyPeer7UserpicBg2 historyPeer8UserpicBg2
"""

def gray(value):
    r, g, b = (int(value[i:i + 2], 16) for i in (1, 3, 5))
    y = round(.3 * r + .59 * g + .11 * b)
    return f'#{y:02x}{y:02x}{y:02x}{value[7:]}'

def surfaces(colors):
    # Match adjacent fills after aliases and per-theme overrides are resolved.
    # Keep dividers between cards, unread badges and hover states distinct.
    for source, targets in (
        ('titleBg', 'titleBgActive titleButtonBg titleButtonBgActive titleButtonCloseBg titleButtonCloseBgActive boxDividerBg boxDividerFg topBarBg'),
        ('windowBg', 'dialogsBg sideBarBg boxBg boxSearchBg lightButtonBg menuBg notificationBg'),
        ('windowBgOver', 'lightButtonBgOver menuBgOver'),
        ('windowBgRipple', 'lightButtonBgRipple menuBgRipple'),
        ('historyComposeAreaBg', 'historyReplyBg historyPinnedBg historyComposeButtonBg'),
    ):
        for key in targets.split():
            if key in colors and source in colors:
                colors[key] = colors[source]
    return colors


def build(palette, night):
    clean = lambda text: re.sub(r'//.*', '', text)
    base = dict(re.findall(r'(?m)^\s*(\w+)\s*:\s*([^;|]+)', clean(palette)))
    scheme = zipfile.ZipFile(io.BytesIO(night)).read('colors.tdesktop-theme').decode()
    dark = dict(re.findall(r'(?m)^\s*(\w+)\s*:\s*([^;]+);', clean(scheme)))
    result = {}
    for name, value in base.items():
        value = dark.get(name, value).split('|')[0].strip()
        result[name] = gray(value) if value.startswith('#') else value
    color = ''
    for word in EXCEPTIONS.split():
        if re.fullmatch(r'[0-9a-f]{6}([0-9a-f]{2})?', word):
            color = gray('#' + word)
        elif word in result:
            result[word] = color
    def resolve(name):
        while not result[name].startswith('#'):
            name = result[name]
        return result[name]
    return surfaces({name: resolve(name) for name in result})

# Over photos and videos nothing changes with the theme.
KEEP = re.compile(r'(mediaview|imageBg|shadow|Shadow|msgDateImg|msgService|youtube|songCover|roundImage|historyFileThumb|historyVideo|photoCropFade|call(?!ArrowFg|ArrowMissed)|groupCall|toast|importantTooltip|tooltip|spellUnderline|layerBg|titleButtonClose\w*Over|transparent|premium|settingsIcon|radialFg|radialBg|historyFileRadial|introCoverPlane|storie|botKbInline)')

LIGHT = """
ffffff titleBg titleBgActive titleButtonBg titleButtonBgActive titleButtonCloseBg titleButtonCloseBgActive boxDividerBg boxDividerFg topBarBg
f3f3f5 dialogsBg windowBg boxBg menuBg lightButtonBg
e9e9ec dialogsBgOver windowBgOver menuBgOver lightButtonBgOver sideBarBgActive
dcdce0 windowBgRipple lightButtonBgRipple
efeff1 sideBarBg historyComposeAreaBg historyReplyBg historyPinnedBg historyComposeButtonBg filterInputInactiveBg
e6e6e9 filterInputActiveBg
e9e9ec msgInBg
d6d6da msgInBgSelected
75757b windowSubTextFg dialogsTextFg dialogsDateFg placeholderFg msgInDateFg historyStatusFg
"""


def variants(black):
    """White, graphite and sand themes, all are made from the black one."""
    def parts(value):
        return [int(value[i:i + 2], 16) for i in (1, 3, 5)], value[7:]
    def make(change):
        result = {}
        for name, value in black.items():
            rgb, alpha = parts(value)
            if KEEP.match(name) or KEEP.search(name):
                result[name] = value
            else:
                result[name] = '#' + ''.join(f'{max(0, min(255, round(v))):02x}' for v in change(rgb[0])) + alpha
        return result
    light = make(lambda v: [255 - v] * 3)
    color = ''
    for word in LIGHT.split():
        if re.fullmatch(r'[0-9a-f]{6}', word):
            color = '#' + word
        elif word in light:
            light[word] = color
    return {
        'day-blue': surfaces(light),
        'night': make(lambda v: [v + (255 - v) * .105, v + (255 - v) * .105, v + (255 - v) * .118]),
        'night-green': make(lambda v: [v * .955 + 22, v * .90 + 17, v * .81 + 11]),
    }
