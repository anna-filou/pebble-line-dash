module.exports = [
  {
    "type": "heading",
    "defaultValue": "Line Dash"
  },
  {
    "type": "section",
    "items": [
      {
        "type": "heading",
        "defaultValue": "Dial"
      },
      {
        "type": "select",
        "messageKey": "SCALE_STYLE",
        "label": "Scale",
        "description": "How the hour is divided and what the marks are made of. Quarters and tenths are both ruled down to five minutes and share the square-ended hour and half hour; they differ in what counts in between. Classic is the quieter dial the watchface started out with, round-ended and stopping at ten minutes.",
        "defaultValue": 2,
        "options": [
          { "label": "Quarters — 60/30/15/5, all strokes", "value": 2 },
          { "label": "Tenths — 60/30/10, dot at five", "value": 1 },
          { "label": "Classic — round marks, tenths", "value": 0 }
        ]
      },
      {
        "type": "select",
        "messageKey": "HOUR_SIZE",
        "label": "Hour numbers",
        "description": "How large the hours are set. They hang from the same line under the ticks and grow inwards, so what limits them is the minute circle: large takes the biggest size that still clears it. Largest goes past that and turns the minute circle off to make the room — the time is then read off the scale alone.",
        "defaultValue": 0,
        "options": [
          { "label": "Standard", "value": 0 },
          { "label": "Large", "value": 1 },
          { "label": "Largest (no minute circle)", "value": 2 }
        ]
      }
    ]
  },
  {
    "type": "section",
    "items": [
      {
        "type": "heading",
        "defaultValue": "Hand"
      },
      {
        "type": "toggle",
        "messageKey": "SHOW_MINUTE",
        "label": "Minute circle",
        "description": "Show the digital minute in the circle riding on the hand.",
        "defaultValue": true
      },
      {
        "type": "toggle",
        "messageKey": "MINUTE_COLON",
        "label": "Colon before the minute",
        "description": "Off: the circle shows the bare minute, set in larger type since it has the room to itself.",
        "defaultValue": true
      },
      {
        "type": "select",
        "messageKey": "HAND_STYLE",
        "label": "Hand",
        "description": "How far the hand reaches: past the hour marks, stopping just short of the scale so the mark it points at stays visible, or across the whole dial.",
        "defaultValue": 0,
        "options": [
          { "label": "Needle past the marks", "value": 0 },
          { "label": "Needle short of the scale", "value": 2 },
          { "label": "Across the dial", "value": 1 }
        ]
      },
      {
        "type": "color",
        "messageKey": "ACCENT_COLOR",
        "label": "Accent color",
        "description": "Color of the hand and the minute circle.",
        "defaultValue": "FF0000"
      }
    ]
  },
  {
    "type": "section",
    "items": [
      {
        "type": "heading",
        "defaultValue": "Date pill"
      },
      {
        "type": "toggle",
        "messageKey": "SHAKE_PILL",
        "label": "Show on shake",
        "description": "Bring the date pill up with a flick of the wrist. Sustained motion like cycling is filtered out either way; turn this off to keep the pill down completely. The battery gauge on the charger is not affected.",
        "defaultValue": true
      },
      {
        "type": "toggle",
        "messageKey": "PILL_BATTERY",
        "label": "Battery on second shake",
        "description": "Shake again while the date pill is up and it turns into a battery gauge. Also shown by itself while the watch is on the charger.",
        "defaultValue": true
      }
    ]
  },
  {
    "type": "submit",
    "defaultValue": "Save"
  }
];
