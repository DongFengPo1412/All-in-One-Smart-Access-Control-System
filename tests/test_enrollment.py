"""Exercise the K210 enrollment code without importing board-specific drivers."""
import ast
import binascii
from io import BytesIO
from pathlib import Path
import unittest
from unittest.mock import Mock


def boot(content=b''):
    script = Path(__file__).resolve().parents[1] / 'K210_Project' / 'boot.py'
    tree = ast.parse(script.read_bytes())
    # Execute the actual SD setup and enrollment routines only.
    tree.body = [node for node in tree.body if
                 (isinstance(node, ast.FunctionDef)
                  and node.name in ('enrollment_requested', 'save_feature'))
                 or isinstance(node, ast.Try)]
    env = dict(names=list(range(10)), record_ftrs=[], ubinascii=binascii,
               print=Mock(), open=Mock(return_value=BytesIO(content)), storage_ready=True)
    exec(compile(tree, str(script), 'exec'), env)
    return env


class EnrollmentTests(unittest.TestCase):
    def test_one_detection_per_button_edge(self):
        request = boot()['enrollment_requested']
        for detections in (None, [], ['a', 'b'], ['b', 'a']):
            self.assertFalse(request(True, detections))
        self.assertFalse(request(False, ['a']))
        self.assertTrue(request(True, ['a']))

    def test_persist_before_updating_memory(self):
        env = boot()
        class Disk(BytesIO):
            def close(self):
                self.saved = self.getvalue()
                self.before = list(env['record_ftrs'])
                super().close()
        disk = Disk()
        env['open'].return_value = disk
        self.assertTrue(env['save_feature'](b'abc'))
        env['open'].assert_called_with('/sd/data.txt', 'ab')
        self.assertTrue(disk.closed)
        self.assertEqual(disk.before, [])
        self.assertEqual(env['record_ftrs'], [b'abc'])
        self.assertEqual(boot(disk.saved)['record_ftrs'], [b'abc'])

    def test_failed_append_disables_further_writes(self):
        for problem in ('open', 'short', 'write', 'close'):
            env = boot()
            class Disk(BytesIO):
                def write(self, data):
                    if problem == 'short':
                        return len(data) - 1
                    if problem == 'write':
                        raise OSError('write')
                    return super().write(data)

                def close(self):
                    super().close()
                    if problem == 'close':
                        raise OSError('close')
            if problem == 'open':
                env['open'].side_effect = OSError('open')
            else:
                env['open'].return_value = Disk()
            self.assertFalse(env['save_feature'](b'abc'))
            self.assertFalse(env['save_feature'](b'def'))
            self.assertEqual(env['open'].call_count, 2)  # one read, one attempt
            self.assertEqual(env['record_ftrs'], [])
            self.assertTrue(env['print'].called)

    def test_incomplete_records_do_not_merge(self):
        for tail in (b'YWJ', b'YWJj', b'\n', b'!!!\n'):
            env = boot(b'ZGVm\n' + tail)
            self.assertFalse(env['save_feature'](b'abc'))
            self.assertEqual(env['record_ftrs'], [b'def'])
            env['open'].assert_called_once()

    def test_empty_feature_or_full_list(self):
        self.assertFalse(boot()['save_feature'](b''))
        env = boot(b'YWJj\n' * 11)
        self.assertEqual(len(env['record_ftrs']), 10)
        self.assertFalse(env['save_feature'](b'abc'))
        env['open'].assert_called_once()


if __name__ == '__main__':
    unittest.main()
