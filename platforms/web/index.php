<?php
// The same page as index.html, with a card for Discord and other messengers: they want whole addresses. Without PHP index.html works alone.
$u = 'https://' . preg_replace('/[^\w.:-]/', '', $_SERVER['HTTP_HOST'] ?? '') . rtrim(dirname($_SERVER['SCRIPT_NAME']), '/\\');
$t = "Zagraj w Rusty '94 w przeglądarce / Play Rusty '94 in the browser"; $d = 'Łowczyni wampirów z PC-98 (1993). Bez instalowania, na komputerze i telefonie. / The vampire hunter of the PC-98 (1993). Nothing to install.';
$m = ['og:type' => 'website', 'og:site_name' => "Rusty '94", 'og:url' => $u . '/', 'og:title' => $t, 'og:description' => $d, 'og:image' => dirname($u) . '/img/podglad.png?' . @filemtime(__DIR__ . '/../img/podglad.png'), 'og:image:width' => '1280', 'og:image:height' => '800'];
$k = '<meta name="theme-color" content="#c8283c"><meta name="twitter:card" content="summary_large_image"><meta name="description" content="' . htmlspecialchars($d) . '">';
foreach ($m as $n => $x) { $k .= '<meta property="' . $n . '" content="' . htmlspecialchars($x, ENT_QUOTES) . '">'; }
if (is_file(__DIR__ . '/../lib.php')) { require __DIR__ . '/../lib.php'; zapiszRobota(); }          // on the project's page: messengers that came for a preview
header('Content-Type: text/html; charset=utf-8'); header('Cache-Control: no-cache');
echo str_replace('<meta name="theme-color" content="#0b080e"><!--karta-->', $k, file_get_contents(__DIR__ . '/index.html'));
