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
        "type": "toggle",
        "messageKey": "FINE_TICKS",
        "label": "Fine ticks",
        "description": "Draw the scale as thin bars, with hour, half hour and 10 minutes told apart by length alone, instead of thick marks and round dots.",
        "defaultValue": false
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
        "type": "toggle",
        "messageKey": "HAND_STYLE",
        "label": "Full-length hand",
        "description": "On: the hand runs across the whole dial. Off: it ends in a fine needle tip past the hour marks.",
        "defaultValue": false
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
