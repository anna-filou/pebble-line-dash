var Clay = require('@rebble/clay');
var clayConfig = require('./config');
var customClay = require('./custom-clay');
var clay = new Clay(clayConfig, customClay);

// Emulator only. In the emulator Clay proxies the configuration page through a
// remote site that is served over HTTP, which browsers that prefer HTTPS stall
// on for minutes. The same proxy page is kept in dev/clay-proxy.html and is
// served from disk instead. The path below is absolute and has to be adjusted
// if the repository moves. On a phone this branch never runs, Clay opening the
// configuration page directly.
if (typeof Pebble === 'undefined' || Pebble.platform === 'pypkjs') {
  var emuGenerateUrl = clay.generateUrl.bind(clay);
  clay.generateUrl = function() {
    return emuGenerateUrl().replace(
      'http://clay.pebble.com.s3-website-us-west-2.amazonaws.com/#',
      'file:///home/padre/dev/pebble_line_dash/watchface/dev/clay-proxy.html#'
    );
  };
}
